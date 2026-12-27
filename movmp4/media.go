package main

import (
	"bufio"
	"context"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
)

// Info décrit ce que FFmpeg a trouvé dans un fichier.
type Info struct {
	Duration float64
	Video    string // codec vidéo, vide s'il n'y a pas d'image
	Audio    string // codec audio, vide s'il n'y a pas de son
	EightBit bool   // image 4:2:0 8 bits, lisible partout
	HDR      bool
}

var (
	reDur   = regexp.MustCompile(`Duration: (\d+):(\d+):(\d+(?:\.\d+)?)`)
	reVideo = regexp.MustCompile(`Stream #0:\d+.*?: Video: (\w+)(.*)`)
	reAudio = regexp.MustCompile(`Stream #0:\d+.*?: Audio: (\w+)`)
)

func parseInfo(out string) Info {
	var in Info
	if m := reDur.FindStringSubmatch(out); m != nil {
		h, _ := strconv.ParseFloat(m[1], 64)
		mn, _ := strconv.ParseFloat(m[2], 64)
		s, _ := strconv.ParseFloat(m[3], 64)
		in.Duration = h*3600 + mn*60 + s
	}
	for _, m := range reVideo.FindAllStringSubmatch(out, -1) {
		if strings.Contains(m[2], "(attached pic)") {
			continue
		}
		in.Video = m[1]
		in.EightBit = strings.Contains(m[2], "yuv420p(") || strings.Contains(m[2], "yuv420p,") ||
			strings.Contains(m[2], "yuvj420p")
		in.HDR = strings.Contains(m[2], "arib-std-b67") || strings.Contains(m[2], "smpte2084")
		break
	}
	if m := reAudio.FindStringSubmatch(out); m != nil {
		in.Audio = m[1]
	}
	return in
}

func probe(path string) (Info, error) {
	cmd := exec.Command(ffmpegPath(), "-hide_banner", "-i", path)
	hide(cmd)
	out, err := cmd.CombinedOutput() // code de sortie non nul normal : aucune sortie demandée
	var ee *exec.ExitError
	if err != nil && !errors.As(err, &ee) {
		return Info{}, fmt.Errorf("moteur vidéo introuvable : réinstallez l'application")
	}
	in := parseInfo(string(out))
	if in.Video == "" {
		return in, errors.New("ce fichier ne contient pas de vidéo lisible")
	}
	return in, nil
}

func (in Info) videoCopy() bool { return in.Video == "h264" && in.EightBit && !in.HDR }

// direct : le navigateur sait lire le fichier tel quel.
func (in Info) direct() bool {
	return in.videoCopy() && (in.Audio == "" || in.Audio == "aac" || in.Audio == "mp3")
}

// filter ramène les images HDR (iPhone) à des couleurs normales.
func (in Info) filter() string {
	f := "scale=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p"
	if in.HDR {
		f = "zscale=t=linear:npl=100,format=gbrpf32le,zscale=p=bt709,tonemap=hable:desat=0," +
			"zscale=t=bt709:m=bt709:r=tv,format=yuv420p," + f
	}
	return f
}

func convertArgs(src, dst string, in Info) []string {
	a := []string{"-hide_banner", "-nostdin", "-loglevel", "error", "-y", "-i", src,
		"-map", "0:V:0", "-map", "0:a:0?", "-map_metadata", "0"}
	if in.videoCopy() {
		a = append(a, "-c:v", "copy")
	} else {
		a = append(a, "-vf", in.filter(), "-c:v", "libx264", "-preset", "veryfast", "-crf", "18")
	}
	if in.Audio == "aac" {
		a = append(a, "-c:a", "copy")
	} else {
		a = append(a, "-c:a", "aac", "-b:a", "256k")
	}
	return append(a, "-movflags", "+faststart", "-progress", "pipe:1", "-f", "mp4", dst)
}

func streamArgs(src string, start float64, in Info, webm bool) []string {
	a := []string{"-hide_banner", "-nostdin", "-loglevel", "error",
		"-ss", strconv.FormatFloat(start, 'f', 3, 64), "-i", src,
		"-map", "0:V:0", "-map", "0:a:0?", "-sn", "-dn",
		"-vf", "scale=w='min(1280,iw)':h=-2," + in.filter()}
	if webm {
		return append(a, "-c:v", "libvpx", "-deadline", "realtime", "-cpu-used", "8", "-b:v", "4M",
			"-c:a", "libopus", "-ac", "2", "-f", "webm", "pipe:1")
	}
	return append(a, "-c:v", "libx264", "-preset", "ultrafast", "-crf", "21", "-g", "30",
		"-c:a", "aac", "-ac", "2", "-b:a", "192k",
		"-movflags", "frag_keyframe+empty_moov+default_base_moof", "-f", "mp4", "pipe:1")
}

// freeName choisit un nom à côté de l'original, sans jamais écraser un fichier.
func freeName(src string) string {
	base := strings.TrimSuffix(src, filepath.Ext(src))
	dst := base + ".mp4"
	for i := 1; ; i++ {
		if _, err := os.Lstat(dst); os.IsNotExist(err) {
			return dst
		}
		dst = fmt.Sprintf("%s (%d).mp4", base, i)
	}
}

func convert(ctx context.Context, src string, in Info, progress func(float64)) (string, error) {
	tmpf, err := os.CreateTemp(filepath.Dir(src), ".conversion-*.tmp")
	if err != nil {
		return "", errors.New("impossible d'écrire dans ce dossier : copiez la vidéo ailleurs, par exemple sur le Bureau")
	}
	tmp := tmpf.Name()
	tmpf.Close()
	defer os.Remove(tmp) // sans effet une fois le fichier renommé

	cmd := exec.CommandContext(ctx, ffmpegPath(), convertArgs(src, tmp, in)...)
	hide(cmd)
	var stderr strings.Builder
	cmd.Stderr = &stderr
	out, err := cmd.StdoutPipe()
	if err != nil {
		return "", err
	}
	if err := cmd.Start(); err != nil {
		return "", err
	}
	sc := bufio.NewScanner(out)
	for sc.Scan() {
		if v, ok := strings.CutPrefix(sc.Text(), "out_time_us="); ok && in.Duration > 0 {
			if us, err := strconv.ParseFloat(v, 64); err == nil {
				progress(max(0, min(us/1e6/in.Duration, 1)))
			}
		}
	}
	io.Copy(io.Discard, out)
	if err := cmd.Wait(); err != nil {
		if ctx.Err() != nil {
			return "", ctx.Err()
		}
		lines := strings.Split(strings.TrimSpace(stderr.String()), "\n")
		return "", fmt.Errorf("échec de la conversion : %s", lines[len(lines)-1])
	}
	dst := freeName(src)
	return dst, os.Rename(tmp, dst)
}
