"""Les étapes du traitement d'un cours : transcription, traduction, voix française, sous-titres.

Chaque étape écrit son résultat sur le disque : si le PC s'éteint ou si l'on met en pause,
le travail reprend là où il s'était arrêté.
"""
from __future__ import annotations

import gc
import logging
import re
import wave
from pathlib import Path

import numpy as np

from . import config, media
from .langs import TARGET, lang_name, nllb_code
from .media import Cancelled

log = logging.getLogger(__name__)


class PipelineError(Exception):
    """Erreur expliquée en français, affichée telle quelle dans l'interface."""


# ---------------------------------------------------------------- utilitaires

def fmt_ts(t: float, sep: str = ".") -> str:
    t = max(0.0, t)
    ms = int(round(t * 1000))
    h, ms = divmod(ms, 3_600_000)
    m, ms = divmod(ms, 60_000)
    s, ms = divmod(ms, 1000)
    return f"{h:02d}:{m:02d}:{s:02d}{sep}{ms:03d}"


def words_to_sentences(words: list[dict], max_len: float = 12.0, max_gap: float = 1.2) -> list[dict]:
    """Regroupe les mots horodatés en phrases (pour bien traduire et bien doubler)."""
    out: list[dict] = []
    cur: list[dict] = []

    def flush():
        if cur:
            text = "".join(w["word"] for w in cur).strip()
            text = re.sub(r"\s+", " ", text)
            if text:
                out.append({"start": cur[0]["start"], "end": cur[-1]["end"], "text": text})
            cur.clear()

    for i, w in enumerate(words):
        if cur and (w["start"] - cur[-1]["end"] > max_gap):
            flush()
        cur.append(w)
        dur = cur[-1]["end"] - cur[0]["start"]
        ends_sentence = w["word"].strip().endswith((".", "?", "!", "…", "。", "？", "！"))
        soft_break = w["word"].strip().endswith((",", ";", ":", "，"))
        if (ends_sentence and dur > 1.0) or dur >= max_len or (soft_break and dur >= max_len * 0.6):
            flush()
    flush()
    return out


# ---------------------------------------------------------------- étape 0 : préparation

def prepare(src: Path, work: Path, cancel, progress) -> dict:
    info = media.probe(src)
    if info["duration"] <= 0:
        raise PipelineError("Impossible de lire la durée de ce fichier : il est peut-être abîmé.")
    audio = work / "audio16k.wav"
    done = config.read_json(work / "transcription.json")
    if not audio.exists() and not (done and done.get("sentences")):
        tmp = work / "audio16k.tmp.wav"
        media.run_ffmpeg(
            ["-i", str(src), "-vn", "-ac", "1", "-ar", "16000", "-f", "wav", str(tmp)],
            cancel=cancel, duration=info["duration"], on_progress=lambda f: progress(f * 0.5),
        )
        tmp.replace(audio)

    # Une copie lisible par le lecteur intégré, seulement si le fichier d'origine ne l'est pas.
    needs_preview = (
        src.suffix.lower() not in media.BROWSER_CONTAINERS
        or (info["video"] and info["video"] not in media.BROWSER_VIDEO)
        or info["audio"] not in media.BROWSER_AUDIO
    )
    info["preview"] = None
    if needs_preview:
        preview = work / "apercu.mp4"
        if not preview.exists():
            tmp = work / "apercu.tmp.mp4"
            if info["video"]:
                vargs = ["-c:v", "copy"] if info["video"] == "h264" else [
                    "-c:v", "libx264", "-preset", "veryfast", "-crf", "23", "-pix_fmt", "yuv420p",
                    "-threads", str(config.cpu_threads())]
                args = ["-i", str(src), "-map", "0:v:0", "-map", "0:a:0", *vargs,
                        "-c:a", "aac", "-b:a", "160k", "-movflags", "+faststart", str(tmp)]
            else:
                args = ["-i", str(src), "-vn", "-c:a", "aac", "-b:a", "160k", str(tmp)]
            media.run_ffmpeg(args, cancel=cancel, duration=info["duration"],
                             on_progress=lambda f: progress(0.5 + f * 0.5))
            tmp.replace(preview)
        info["preview"] = preview.name
    progress(1.0)
    return info


# ---------------------------------------------------------------- étape 1 : transcription

CHUNK_SECONDS = 20 * 60  # on traite le son par tranches de 20 min : la mémoire reste faible


def _wav_chunks(path: Path):
    """Découpe le son (mono, 16 kHz) en tranches, coupées dans un moment de silence."""
    sr = 16000
    with wave.open(str(path), "rb") as w:
        if w.getframerate() != sr or w.getnchannels() != 1 or w.getsampwidth() != 2:
            raise PipelineError("Le son extrait n'a pas le bon format.")
        total = w.getnframes()
        pos = 0
        carry = np.zeros(0, np.int16)
        while pos < total or len(carry):
            want = CHUNK_SECONDS * sr - len(carry)
            data = np.frombuffer(w.readframes(max(0, want)), dtype="<i2")
            pos += len(data)
            buf = np.concatenate([carry, data])
            carry = np.zeros(0, np.int16)
            if pos < total and len(buf) > 20 * sr:
                # cherche le passage le plus calme dans les 10 dernières secondes
                tail = buf[-10 * sr:].astype(np.float32)
                win = sr // 10
                energy = (tail[: len(tail) // win * win].reshape(-1, win) ** 2).mean(axis=1)
                cut = len(buf) - 10 * sr + int(np.argmin(energy)) * win + win // 2
                buf, carry = buf[:cut], buf[cut:]
            yield buf.astype(np.float32) / 32768.0


def _load_whisper(model_dir: Path, gpu: bool):
    from faster_whisper import WhisperModel

    if gpu:
        try:
            return WhisperModel(str(model_dir), device="cuda", compute_type="int8_float16"), True
        except Exception as e:  # noqa: BLE001
            log.warning("Carte graphique indisponible, passage au processeur : %s", e)
    return WhisperModel(str(model_dir), device="cpu", compute_type="int8",
                        cpu_threads=config.cpu_threads(), num_workers=1), False


def speech_coverage(voice16k: Path, words: list[dict]) -> float:
    """Part des moments où la voix isolée est présente qui sont couverts par des mots reconnus."""
    sr, hop = 16000, 1600  # trames de 0,1 s
    rms = []
    with wave.open(str(voice16k), "rb") as w:
        while True:
            d = np.frombuffer(w.readframes(hop * 600), dtype="<i2")
            if not len(d):
                break
            d = d[: len(d) // hop * hop].astype(np.float32).reshape(-1, hop) / 32768.0
            rms.append(np.sqrt((d ** 2).mean(axis=1)))
    if not rms:
        return 1.0
    rms = np.concatenate(rms)
    voiced = rms > max(0.01, 0.15 * float(np.percentile(rms, 95)))
    if voiced.sum() < 20:  # moins de 2 s de voix : rien à comparer
        return 1.0
    covered = np.zeros_like(voiced)
    for w_ in words:
        a, b = int((w_["start"] - 0.4) * 10), int((w_["end"] + 0.4) * 10) + 1
        covered[max(0, a):max(0, b)] = True
    return float((voiced & covered).sum() / voiced.sum())


def _transcribe_pass(state: dict, model_dir: Path, path: Path, duration: float, vad: bool,
                     cancel, progress) -> tuple[list[dict], str | None]:
    words: list[dict] = []
    lang = None
    offset = 0.0
    for audio in _wav_chunks(path):
        chunk_len = len(audio) / 16000
        while True:
            try:
                segments, info = state["model"].transcribe(
                    audio, beam_size=5, vad_filter=vad,
                    word_timestamps=True, condition_on_previous_text=False, language=lang,
                    no_speech_threshold=0.6, log_prob_threshold=-1.0,
                )
                chunk_words = []
                for seg in segments:
                    if cancel():
                        raise Cancelled()
                    if not vad and seg.no_speech_prob > 0.6 and seg.avg_logprob < -0.8:
                        continue  # sans détecteur, on écarte ce qui ressemble à de la musique seule
                    for w in seg.words or []:
                        chunk_words.append({"start": offset + float(w.start), "end": offset + float(w.end),
                                            "word": w.word})
                    progress(min(0.99, (offset + float(seg.end)) / max(duration, 1.0)))
                break
            except Cancelled:
                raise
            except Exception as e:  # noqa: BLE001
                if not state["gpu"]:
                    raise
                log.warning("Erreur sur la carte graphique, on continue avec le processeur : %s", e)
                state["model"] = None
                gc.collect()
                state["model"], state["gpu"] = _load_whisper(model_dir, False)
        if lang is None and chunk_words:
            lang = info.language  # la langue détectée au début vaut pour tout le cours
        words.extend(chunk_words)
        offset += chunk_len
        del audio
    return words, lang


def transcribe(work: Path, duration: float, cancel, progress) -> dict:
    out = work / "transcription.json"
    cached = config.read_json(out)
    if cached and cached.get("sentences"):
        return cached
    # (une transcription vide d'une version précédente est refaite)

    settings = config.load_settings()
    model_dir = config.whisper_model_dir(settings["quality"])
    if not (model_dir / "model.bin").exists():
        installed = config.installed_qualities()
        if not installed:
            raise PipelineError("Le modèle de reconnaissance vocale n'est pas installé. Relance l'installation.")
        model_dir = config.whisper_model_dir(installed[0])

    # 1) on écoute le son d'origine ; 2) si la voix isolée (sans piano ni musique) montre que des
    # passages parlés ont été manqués — l'intervenant parle en jouant —, on réécoute la voix isolée.
    original = work / "audio16k.wav"
    clean = work / "audio16k_voix.wav"
    state = {"model": None, "gpu": False}
    state["model"], state["gpu"] = _load_whisper(model_dir, bool(settings.get("use_gpu")))
    has_clean = clean.exists()
    try:
        path = original if original.exists() else clean
        words, lang = _transcribe_pass(state, model_dir, path, duration, True, cancel,
                                       lambda x: progress((0.5 if has_clean else 0.9) * x))
        if has_clean and path == original:
            cov = speech_coverage(clean, words)
            log.info("Parole reconnue sur %.0f %% des passages où l'intervenant parle", cov * 100)
            if cov < 0.8:
                alt, lang2 = _transcribe_pass(state, model_dir, clean, duration, True, cancel,
                                              lambda x: progress(0.5 + 0.4 * x))
                if len(alt) > len(words) * 1.1:
                    words, lang, path = alt, lang2, clean
        minutes = max(duration, 1.0) / 60
        if duration > 30 and len(words) / minutes < 3:
            # Presque rien trouvé : le détecteur de parole a pu être trompé par la musique.
            log.info("Peu de paroles trouvées (%d mots) : nouvelle écoute sans détecteur de parole", len(words))
            again, lang2 = _transcribe_pass(state, model_dir, clean if has_clean else path, duration, False,
                                            cancel, lambda x: progress(0.9 + 0.09 * x))
            if len(again) > len(words):
                words, lang = again, lang2
    finally:
        state["model"] = None
        gc.collect()

    lang = lang or "en"
    sentences = words_to_sentences(words)
    data = {"lang": lang, "lang_name": lang_name(lang), "sentences": sentences}
    config.write_json_atomic(out, data)
    progress(1.0)
    return data


# ---------------------------------------------------------------- étape 2 : traduction

_SENT_END = re.compile(r"(?<=[.!?…])[\"'»”)]*\s+(?=\S)|(?<=[。！？])")


def split_sentences(text: str) -> list[str]:
    """Coupe un passage en phrases. Les morceaux de moins de 3 mots (« Mr. », « 1. »…) restent
    attachés à la phrase suivante pour ne pas casser les abréviations."""
    raw = [p.strip() for p in _SENT_END.split(text.strip()) if p and p.strip()]
    out: list[str] = []
    carry = ""
    for p in raw:
        p = f"{carry} {p}".strip() if carry else p
        carry = ""
        if len(p.split()) < 3 and len(p) < 12 and not re.search(r"[\u3000-\u9fff\uac00-\ud7af]", p):
            carry = p
            continue
        out.append(p)
    if carry:
        if out:
            out[-1] = f"{out[-1]} {carry}"
        else:
            out.append(carry)
    return out


class Translator:
    def __init__(self):
        import ctranslate2
        import sentencepiece as spm

        d = config.MODELS_DIR / "nllb"
        if not (d / "model.bin").exists():
            raise PipelineError("Le modèle de traduction n'est pas installé. Relance l'installation.")
        self.sp = spm.SentencePieceProcessor(model_file=str(d / "sentencepiece.bpe.model"))
        self.tr = ctranslate2.Translator(str(d), device="cpu", compute_type="int8",
                                         inter_threads=1, intra_threads=config.cpu_threads())

    def translate(self, texts: list[str], src_code: str, cancel, progress, batch: int = 12) -> list[str]:
        """Traduit chaque passage en entier (le contexte donne une meilleure traduction), puis vérifie
        qu'aucune phrase n'a été oubliée : le modèle saute parfois la 2e phrase d'un passage.
        Dans ce cas seulement, le passage est retraduit phrase par phrase."""
        full = self._translate(texts, src_code, cancel, lambda x: progress(0.85 * x), batch)
        pieces: list[str] = []
        owner: list[int] = []
        for i, (t, f) in enumerate(zip(texts, full)):
            parts = split_sentences(t)
            # Le français est en général un peu plus long que l'original : une traduction nettement plus
            # courte, ou qui a moins de phrases sans être plus longue, a sauté un morceau.
            ratio = len(f) / max(1, len(t))
            if len(parts) > 1 and (ratio < 0.75 or (len(split_sentences(f)) < len(parts) and ratio < 1.0)):
                pieces += parts
                owner += [i] * len(parts)
        if pieces:
            log.info("Retraduction phrase par phrase de %d passage(s)", len(set(owner)))
            done = self._translate(pieces, src_code, cancel, lambda x: progress(0.85 + 0.15 * x), batch)
            redo: dict[int, list[str]] = {}
            for i, d in zip(owner, done):
                if d:
                    redo.setdefault(i, []).append(d)
            for i, parts in redo.items():
                full[i] = " ".join(parts)
        progress(1.0)
        return full

    def _translate(self, texts: list[str], src_code: str, cancel, progress, batch: int) -> list[str]:
        order = sorted(range(len(texts)), key=lambda i: len(texts[i]))
        result: list[str] = [""] * len(texts)
        for b in range(0, len(order), batch):
            if cancel():
                raise Cancelled()
            idx = order[b:b + batch]
            toks = [self.sp.encode(texts[i], out_type=str)[:400] + ["</s>", src_code] for i in idx]
            res = self.tr.translate_batch(
                toks, target_prefix=[[TARGET]] * len(idx), beam_size=4,
                max_decoding_length=300, no_repeat_ngram_size=4, repetition_penalty=1.05,
            )
            for i, r in zip(idx, res):
                hyp = [t for t in r.hypotheses[0] if t != TARGET]
                result[i] = self.sp.decode(hyp).strip()
            progress(min(1.0, (b + len(idx)) / max(1, len(order))))
        return result


def translate(work: Path, tx: dict, cancel, progress) -> dict:
    out = work / "traduction.json"
    cached = config.read_json(out)
    if cached:
        return cached
    sents = tx["sentences"]
    if tx["lang"] == "fr":
        fr = [s["text"] for s in sents]
    else:
        code = nllb_code(tx["lang"])
        if not code:
            raise PipelineError(f"La langue détectée ({lang_name(tx['lang'])}) n'est pas prise en charge.")
        translator = Translator()
        try:
            fr = translator.translate([s["text"] for s in sents], code, cancel, progress)
        finally:
            del translator
            gc.collect()
    data = {"sentences": [{**s, "fr": f} for s, f in zip(sents, fr)]}
    config.write_json_atomic(out, data)
    progress(1.0)
    return data


# ---------------------------------------------------------------- étape 3 : voix française

def _synth(voice, text: str, length_scale: float) -> np.ndarray:
    from piper_tts import SynthesisConfig

    chunks = [c.audio_float_array for c in voice.synthesize(text, SynthesisConfig(length_scale=length_scale))]
    return np.concatenate(chunks) if chunks else np.zeros(0, np.float32)


def dub(work: Path, tr: dict, duration: float, voice_key: str, cancel, progress) -> str:
    """Fabrique la piste audio française, calée sur le minutage de l'intervenant."""
    out = work / f"voix_{voice_key}.m4a"
    if out.exists():
        return out.name
    from piper_tts import PiperVoice

    vinfo = config.VOICES.get(voice_key) or config.VOICES["homme"]
    vpath = config.MODELS_DIR / "voix" / vinfo["file"]
    if not vpath.exists():
        raise PipelineError("La voix française n'est pas installée. Relance l'installation.")
    voice = PiperVoice.load(str(vpath))
    sr = voice.config.sample_rate
    sents = [s for s in tr["sentences"] if s["fr"].strip()]
    track = np.zeros(int((duration + 2) * sr), np.float32)
    cursor = 0
    spoken_at: list[list[float]] = []  # moments où la voix française parle
    try:
        for i, s in enumerate(sents):
            if cancel():
                raise Cancelled()
            next_start = sents[i + 1]["start"] if i + 1 < len(sents) else duration + 1.0
            slot = max(0.4, next_start - s["start"])
            audio = _synth(voice, s["fr"], 1.0)
            spoken = len(audio) / sr
            if spoken > slot * 1.03:
                # Trop long pour la place disponible : on parle un peu plus vite (au plus ×1,45).
                audio = _synth(voice, s["fr"], max(0.69, slot / spoken))
            pos = max(int(s["start"] * sr), cursor)
            end = pos + len(audio)
            if end > len(track):
                track = np.concatenate([track, np.zeros(end - len(track) + sr, np.float32)])
            track[pos:end] += audio
            spoken_at.append([round(pos / sr, 3), round(end / sr, 3)])
            cursor = end + int(0.05 * sr)
            progress(0.95 * (i + 1) / max(1, len(sents)))
    finally:
        del voice
        gc.collect()

    pcm = (np.clip(track, -1.0, 1.0) * 32767).astype("<i2")
    wav = work / "voix.tmp.wav"
    with wave.open(str(wav), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(pcm.tobytes())
    tmp = work / "voix.tmp.m4a"
    media.run_ffmpeg(["-i", str(wav), "-c:a", "aac", "-b:a", "96k", str(tmp)], cancel=cancel)
    tmp.replace(out)
    wav.unlink(missing_ok=True)
    config.write_json_atomic(out.with_suffix(".json"), {"speech": merge_intervals(spoken_at)})
    progress(1.0)
    return out.name


def merge_intervals(iv: list[list[float]], gap: float = 0.8) -> list[list[float]]:
    """Fusionne les passages parlés proches : le son d'origine ne « pompe » pas entre deux phrases."""
    out: list[list[float]] = []
    for a, b in sorted(iv):
        if out and a - out[-1][1] <= gap:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return out


# ---------------------------------------------------------------- étape 1 bis : isolation de la voix

def isolate(src: Path, work: Path, cancel, progress) -> bool:
    """Sépare la voix de l'intervenant du piano et de la musique, avant la transcription.
    Produit orig44.wav (son d'origine), voix44.wav (voix seule) et audio16k_voix.wav."""
    from . import separation

    clean = work / "audio16k_voix.wav"
    if clean.exists() and (work / "voix44.wav").exists():
        return True
    done = config.read_json(work / "transcription.json")
    if not separation.available() or (done and done.get("sentences")):
        return False
    orig = work / "orig44.wav"
    voice = work / "voix44.wav"
    media.run_ffmpeg(["-i", str(src), "-map", "0:a:0", "-vn", "-ac", "2", "-ar", "44100",
                      "-c:a", "pcm_s16le", str(orig)], cancel=cancel)
    progress(0.03)
    try:
        separation.isolate_voice(orig, voice, cancel, lambda x: progress(0.03 + 0.94 * x),
                                 gpu=bool(config.load_settings().get("use_gpu")))
    except InterruptedError:
        raise Cancelled() from None
    tmp = work / "audio16k_voix.tmp.wav"
    media.run_ffmpeg(["-i", str(voice), "-ac", "1", "-ar", "16000", "-c:a", "pcm_s16le", str(tmp)],
                     cancel=cancel)
    tmp.replace(clean)
    progress(1.0)
    return True


def cleanup_temp(work: Path) -> None:
    for name in ("audio16k.wav", "audio16k_voix.wav", "orig44.wav", "voix44.wav"):
        (work / name).unlink(missing_ok=True)


# ---------------------------------------------------------------- étape 4 : retrait de la voix d'origine

def remove_voice(src: Path, work: Path, tx: dict, duration: float, channels: str, cancel, progress) -> str | None:
    """Fabrique le « fond » : le son d'origine sans la voix de l'intervenant (piano et musique gardés)."""
    from . import separation

    out = work / "fond.m4a"
    if out.exists():
        return out.name
    if not separation.available():
        log.warning("Modèle de séparation absent : la voix d'origine sera seulement baissée.")
        return None
    wav = work / "orig44.wav"
    isolated = work / "voix44.wav"
    clean = work / "fond.wav"
    try:
        if not (wav.exists() and isolated.exists()):
            isolated = None
            media.run_ffmpeg(["-i", str(src), "-map", "0:a:0", "-vn", "-ac", "2", "-ar", "44100",
                              "-c:a", "pcm_s16le", str(wav)], cancel=cancel)
        progress(0.03)
        regions = separation.speech_regions(tx["sentences"], duration)
        settings = config.load_settings()
        try:
            separation.remove_voice(wav, clean, regions, cancel, lambda x: progress(0.03 + 0.92 * x),
                                    out_channels=1 if channels == "mono" else 2,
                                    gpu=bool(settings.get("use_gpu")), voice_wav=isolated)
        except InterruptedError:
            raise Cancelled() from None
        tmp = work / "fond.tmp.m4a"
        media.run_ffmpeg(["-i", str(clean), "-c:a", "aac", "-b:a", "192k", str(tmp)], cancel=cancel)
        tmp.replace(out)
    finally:
        clean.unlink(missing_ok=True)
        gc.collect()
    progress(1.0)
    return out.name


# ---------------------------------------------------------------- étape 5 : sous-titres

def subtitles(work: Path, tr: dict) -> None:
    sents = tr["sentences"]

    def cues(key: str, srt: bool) -> str:
        lines = [] if srt else ["WEBVTT", ""]
        for n, s in enumerate(sents, 1):
            text = s[key].strip()
            if not text:
                continue
            sep = "," if srt else "."
            if srt:
                lines.append(str(n))
            lines.append(f"{fmt_ts(s['start'], sep)} --> {fmt_ts(max(s['end'], s['start'] + 0.8), sep)}")
            lines.append(text)
            lines.append("")
        return "\n".join(lines)

    (work / "francais.vtt").write_text(cues("fr", False), encoding="utf-8")
    (work / "original.vtt").write_text(cues("text", False), encoding="utf-8")
    (work / "francais.srt").write_text(cues("fr", True), encoding="utf-8")
    (work / "original.srt").write_text(cues("text", True), encoding="utf-8")
    txt = []
    for s in sents:
        txt.append(f"[{fmt_ts(s['start'])[:8]}] {s['fr']}")
    (work / "transcription_fr.txt").write_text("\n".join(txt), encoding="utf-8")


# ---------------------------------------------------------------- export de la vidéo doublée

def export(src: Path, work: Path, item: dict, cancel, progress) -> Path:
    settings = config.load_settings()
    voice_file = work / item["voice_file"] if item.get("voice_file") else None
    srt = work / "francais.srt"
    dest_dir = src.parent / "Transcours (français)"
    try:
        dest_dir.mkdir(exist_ok=True)
        probe_file = dest_dir / ".test"
        probe_file.write_text("ok")
        probe_file.unlink()
    except OSError:
        dest_dir = config.DATA_DIR / "exports"
        dest_dir.mkdir(parents=True, exist_ok=True)
    is_video = bool(item.get("video_codec"))
    out = dest_dir / f"{src.stem} (FR){'.mp4' if is_video else '.m4a'}"
    tmp = out.with_name(out.stem + ".en-cours" + out.suffix)
    vol = float(settings["original_volume"])

    fond = work / item["fond_file"] if item.get("fond_file") else None
    has_fond = bool(fond and fond.exists())
    args = ["-i", str(src)]
    n_inputs = 1
    if voice_file and voice_file.exists():
        args += ["-i", str(voice_file)]
        n_inputs += 1
        bg = "[0:a:0]"
        if has_fond:  # fond sans la voix de l'intervenant : on n'entend que le français et la musique
            args += ["-i", str(fond)]
            bg = "[2:a]"
            n_inputs += 1
        # Le son d'origine (musique, piano…) garde son plein volume quand la voix française se tait ;
        # il ne baisse jusqu'à `vol` que pendant qu'elle parle (« ducking »).
        # même disposition (mono/stéréo) que l'original : le son d'origine n'est jamais atténué par une conversion
        fmt = f"aformat=sample_rates=44100:channel_layouts={item.get('channels', 'stereo')}"
        filt = (f"{bg}{fmt},asplit=2[o1][o2];[1:a]{fmt},asplit=2[f1][f2];"
                f"[o1][f1]sidechaincompress=threshold=0.003:ratio=20:attack=30:release=500[dk];"
                f"[o2]volume={vol:.3f}[fl];[dk]volume={1 - vol:.3f}[dk2];"
                f"[fl][dk2][f2]amix=inputs=3:duration=first:normalize=0[m]")
        args += ["-filter_complex", filt]
        amap = ["-map", "[m]"]
    else:
        amap = ["-map", "0:a:0"]
    if is_video:
        args += ["-i", str(srt)]
        sub_index = n_inputs
        vcodec = ["-c:v", "copy"] if item.get("video_codec") == "h264" else [
            "-c:v", "libx264", "-preset", "veryfast", "-crf", "22", "-pix_fmt", "yuv420p",
            "-threads", str(config.cpu_threads())]
        args += ["-map", "0:v:0", *amap, "-map", "0:a:0", "-map", f"{sub_index}:s:0", *vcodec,
                 "-c:a", "aac", "-b:a", "160k", "-c:s", "mov_text",
                 "-metadata:s:a:0", "language=fra", "-metadata:s:a:0", "title=Français",
                 "-metadata:s:a:1", "title=Original",
                 "-metadata:s:s:0", "language=fra", "-disposition:a:0", "default",
                 "-disposition:a:1", "0", "-movflags", "+faststart", str(tmp)]
    else:
        args += [*amap, "-c:a", "aac", "-b:a", "160k", str(tmp)]
    media.run_ffmpeg(args, cancel=cancel, duration=item.get("duration"), on_progress=progress)
    tmp.replace(out)
    try:
        (dest_dir / f"{src.stem} (FR).srt").write_text(srt.read_text(encoding="utf-8"), encoding="utf-8")
    except OSError:
        pass
    progress(1.0)
    return out
