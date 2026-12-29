package main

import (
	"crypto/ed25519"
	"encoding/base32"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func signe(priv ed25519.PrivateKey, code string) string {
	s := base32.StdEncoding.WithPadding(base32.NoPadding).EncodeToString(ed25519.Sign(priv, []byte("LayersKeys|"+code)))
	o := ""
	for len(s) > 8 {
		o += s[:8] + "-"
		s = s[8:]
	}
	return o + s
}

func neuve(t *testing.T, m string) (*licence, ed25519.PrivateKey) {
	pub, priv, _ := ed25519.GenerateKey(nil)
	l := newLicence(m, []string{t.TempDir(), t.TempDir()})
	l.pub = pub
	return l, priv
}

func TestLicence(t *testing.T) {
	l, priv := neuve(t, "windows|abc")
	if l.open() || len(l.code) != 23 {
		t.Fatal("doit être fermé au départ", l.code)
	}
	k := signe(priv, l.code)
	autre := newLicence("windows|abd", nil)
	for _, bad := range []string{"", "bonjour", signe(priv, autre.code), k[:len(k)-3], k + "A"} {
		if l.activate(bad) == nil {
			t.Fatal("clé fausse acceptée", bad)
		}
	}
	if err := l.activate("Voici ta clé de licence :\n\n" + k + "\n\nMerci !"); err != nil {
		t.Fatal(err)
	}
	r := newLicence("WINDOWS|abc ", l.dirs)
	r.pub = l.pub
	if r.state().State != "ok" {
		t.Fatal("licence perdue après fermeture")
	}
	autre.dirs, autre.pub = l.dirs, l.pub
	if autre.open() {
		t.Fatal("licence copiée sur un autre ordinateur")
	}
}

func TestDemo(t *testing.T) {
	l, _ := neuve(t, "x")
	h := time.Unix(1800000000, 0)
	l.now = func() time.Time { return h }
	if l.startDemo() != nil || l.state().Left != "3 j 0 h" {
		t.Fatal(l.state())
	}
	if l.startDemo() == nil {
		t.Fatal("deux démos")
	}
	h = h.Add(50 * time.Hour)
	if s := l.state(); s.State != "demo" || s.Left != "22 h 01 min" {
		t.Fatal(s)
	}
	h = h.Add(-40 * time.Hour) // horloge en arrière
	if s := l.state(); s.Left != "22 h 01 min" {
		t.Fatal(s)
	}
	h = h.Add(45 * time.Hour)
	l.state()
	h = h.Add(18 * time.Hour)
	if !l.open() {
		t.Fatal("coupé pendant le jeu")
	}
	r := newLicence("x", l.dirs)
	r.now, r.pub = l.now, l.pub
	if s := r.state(); s.State != "non" || !s.Used || r.startDemo() == nil {
		t.Fatal("démo finie encore ouverte", s)
	}
	h = h.Add(48 * time.Hour)
	if l.open() {
		t.Fatal("ouvert sans fin")
	}
	os.WriteFile(filepath.Join(l.dirs[0], "demo.dat"), []byte("1900000000 1900000000 aaa"), 0o666)
	if l.open() {
		t.Fatal("démo modifiée à la main")
	}
}
