"""Correspondance entre les langues détectées par Whisper et celles du traducteur NLLB."""

# code Whisper -> (code NLLB, nom en français)
LANGS = {
    "en": ("eng_Latn", "Anglais"),
    "es": ("spa_Latn", "Espagnol"),
    "pt": ("por_Latn", "Portugais"),
    "de": ("deu_Latn", "Allemand"),
    "it": ("ita_Latn", "Italien"),
    "nl": ("nld_Latn", "Néerlandais"),
    "ru": ("rus_Cyrl", "Russe"),
    "uk": ("ukr_Cyrl", "Ukrainien"),
    "pl": ("pol_Latn", "Polonais"),
    "cs": ("ces_Latn", "Tchèque"),
    "ro": ("ron_Latn", "Roumain"),
    "hu": ("hun_Latn", "Hongrois"),
    "el": ("ell_Grek", "Grec"),
    "bg": ("bul_Cyrl", "Bulgare"),
    "sv": ("swe_Latn", "Suédois"),
    "da": ("dan_Latn", "Danois"),
    "no": ("nob_Latn", "Norvégien"),
    "nn": ("nno_Latn", "Norvégien"),
    "fi": ("fin_Latn", "Finnois"),
    "tr": ("tur_Latn", "Turc"),
    "ar": ("arb_Arab", "Arabe"),
    "he": ("heb_Hebr", "Hébreu"),
    "fa": ("pes_Arab", "Persan"),
    "hi": ("hin_Deva", "Hindi"),
    "ur": ("urd_Arab", "Ourdou"),
    "bn": ("ben_Beng", "Bengali"),
    "zh": ("zho_Hans", "Chinois"),
    "ja": ("jpn_Jpan", "Japonais"),
    "ko": ("kor_Hang", "Coréen"),
    "vi": ("vie_Latn", "Vietnamien"),
    "th": ("tha_Thai", "Thaï"),
    "id": ("ind_Latn", "Indonésien"),
    "ms": ("zsm_Latn", "Malais"),
    "tl": ("tgl_Latn", "Tagalog"),
    "sw": ("swh_Latn", "Swahili"),
    "ca": ("cat_Latn", "Catalan"),
    "hr": ("hrv_Latn", "Croate"),
    "sr": ("srp_Cyrl", "Serbe"),
    "sk": ("slk_Latn", "Slovaque"),
    "sl": ("slv_Latn", "Slovène"),
    "lt": ("lit_Latn", "Lituanien"),
    "lv": ("lvs_Latn", "Letton"),
    "et": ("est_Latn", "Estonien"),
    "ta": ("tam_Taml", "Tamoul"),
    "fr": ("fra_Latn", "Français"),
}

TARGET = "fra_Latn"


def nllb_code(lang: str):
    entry = LANGS.get(lang)
    return entry[0] if entry else None


def lang_name(lang: str) -> str:
    entry = LANGS.get(lang)
    return entry[1] if entry else (lang or "?").upper()
