package main

import (
	"context"
	"os"
	"os/exec"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"unicode/utf16"
)

func TestSplitPicked(t *testing.T) {
	enc := func(s string) []uint16 { return utf16.Encode([]rune(s + "\x00\x00")) }
	if g := splitPicked(enc(`C:\Vidéos\a b.mov`)); !reflect.DeepEqual(g, []string{`C:\Vidéos\a b.mov`}) {
		t.Fatal(g)
	}
	if g := splitPicked(enc("C:\\V\x00é.mov\x00b.mov")); !reflect.DeepEqual(g, []string{`C:\V\é.mov`, `C:\V\b.mov`}) {
		t.Fatal(g)
	}
}

// Convertit de vrais MOV : iPhone HDR (HEVC 10 bits), ProRes + PCM, H.264 + AAC, et H.264 sans son.
func TestConvert(t *testing.T) {
	ff, err := exec.LookPath("ffmpeg")
	if err != nil {
		t.Skip("ffmpeg absent")
	}
	t.Setenv("MOVMP4_FFMPEG", ff)
	hdr := "-c:v libx265 -pix_fmt yuv420p10le -color_primaries bt2020 -color_trc arib-std-b67 -colorspace bt2020nc -tag:v hvc1 -c:a aac"
	for name, c := range map[string]struct {
		args   string
		direct bool
	}{
		"hevc hdr": {hdr, false},
		"prores":   {"-c:v prores_ks -c:a pcm_s16le", false},
		"h264 é":   {"-c:v libx264 -pix_fmt yuv420p -c:a aac", true},
		"h264 pcm": {"-c:v libx264 -pix_fmt yuv420p -c:a pcm_s16le", false},
		"muet":     {"-c:v libx264 -pix_fmt yuv420p -an", true},
	} {
		t.Run(name, func(t *testing.T) {
			dir := t.TempDir()
			src := filepath.Join(dir, name+".mov")
			a := append([]string{"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=320x240:d=2", "-f", "lavfi", "-i", "sine=d=2"}, strings.Fields(c.args)...)
			if out, err := exec.Command(ff, append(a, src)...).CombinedOutput(); err != nil {
				t.Fatalf("%v %s", err, out)
			}
			in, err := probe(src)
			if err != nil || in.direct() != c.direct || in.Duration < 1.9 {
				t.Fatalf("%+v %v", in, err)
			}
			if in.HDR != (name == "hevc hdr") {
				t.Fatalf("HDR mal détecté : %+v", in)
			}
			last := 0.0
			os.WriteFile(filepath.Join(dir, name+".mp4"), []byte("à garder"), 0o644)
			out, err := convert(context.Background(), src, in, func(p float64) { last = p })
			if err != nil {
				t.Fatal(err)
			}
			if filepath.Base(out) != name+" (1).mp4" || last < 0.9 {
				t.Fatal(out, last)
			}
			res, err := probe(out)
			if err != nil || !res.direct() || res.Duration < 1.9 || (res.Audio == "") != (in.Audio == "") {
				t.Fatalf("%+v %v", res, err)
			}
			if b, _ := os.ReadFile(filepath.Join(dir, name+".mp4")); string(b) != "à garder" {
				t.Fatal("fichier existant écrasé")
			}
			if l, _ := os.ReadDir(dir); len(l) != 3 {
				t.Fatal("fichier temporaire oublié", l)
			}
		})
	}
}
