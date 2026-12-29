package main

// Licence de JB ChordPilot : une clé = un ordinateur, sans connexion Internet. Même système que Layers Keys :
//   - l'ordinateur a un code JBK-XXXX-XXXX-XXXX-XXXX ; il est différent de celui de Layers Keys, donc chaque logiciel a sa clé ;
//   - la clé est la signature Ed25519 de ce code, faite par « JB Générateur de clés » ; ici, seulement la clé publique ;
//   - démo de 3 jours, à partir du clic sur « Essayer 3 jours ».
// Jamais de coupure pendant qu'on joue : l'état n'est relu qu'au démarrage, avec une limite de 12 heures.

import (
	"crypto/ed25519"
	"crypto/hmac"
	"crypto/sha256"
	"encoding/base32"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"sync"
	"time"
)

var licPub = ed25519.PublicKey{
	0xa7, 0x9f, 0xd0, 0xbd, 0x77, 0xdf, 0x4f, 0xe5, 0xcd, 0xef, 0xc3, 0x66, 0xa4, 0xe0, 0x85, 0xe7,
	0xd3, 0x56, 0x97, 0x7a, 0x55, 0x68, 0xf1, 0x2f, 0x0f, 0xcd, 0xef, 0x7f, 0xa3, 0x94, 0x91, 0x8e,
}

const (
	licMsg    = "LayersKeys|" // le générateur signe toujours avec ce mot : on garde le même
	demoTime  = 72 * time.Hour
	graceTime = 12 * time.Hour
	demoSalt  = "JBPraise.ChordPilot.demo.v1"
)

type licence struct {
	mu    sync.Mutex
	now   func() time.Time
	dirs  []string
	code  string
	pub   ed25519.PublicKey
	ok    bool      // licence valable
	until time.Time // démo : le programme reste ouvert jusque-là
}

type licState struct {
	State string `json:"state"` // "ok", "demo" ou "non"
	Code  string `json:"code"`
	Left  string `json:"left,omitempty"`
	Used  bool   `json:"used"` // la démo a déjà servi
}

func newLicence(machine string, dirs []string) *licence {
	h := sha256.Sum256([]byte("JBCP1|" + strings.ToLower(strings.TrimSpace(machine))))
	x := strings.ToUpper(hex.EncodeToString(h[:8]))
	return &licence{now: time.Now, dirs: dirs, pub: licPub, code: "JBK-" + x[:4] + "-" + x[4:8] + "-" + x[8:12] + "-" + x[12:]}
}

// cleanKey ne garde que les lettres de la clé, même si tout le message a été collé avec des espaces ou des retours à la ligne.
func cleanKey(s string) string {
	return strings.Map(func(r rune) rune {
		if r >= 'A' && r <= 'Z' || r >= '2' && r <= '7' {
			return r
		}
		return -1
	}, strings.ToUpper(s))
}

func (l *licence) valid(key string) bool {
	sig, err := base32.StdEncoding.WithPadding(base32.NoPadding).DecodeString(cleanKey(key))
	return err == nil && len(sig) == ed25519.SignatureSize && ed25519.Verify(l.pub, []byte(licMsg+l.code), sig)
}

// findKey retrouve la clé, même collée avec le reste du message.
func (l *licence) findKey(s string) string {
	if l.valid(s) {
		return cleanKey(s)
	}
	for _, w := range strings.Fields(s) {
		if l.valid(w) {
			return cleanKey(w)
		}
	}
	return ""
}

func (l *licence) write(name, content string) bool {
	ok := false
	for _, d := range l.dirs {
		if os.MkdirAll(d, 0o777) != nil {
			continue
		}
		p := filepath.Join(d, name)
		if os.WriteFile(p, []byte(content), 0o666) == nil {
			os.Chmod(p, 0o666) // un autre compte du même ordinateur doit pouvoir la relire
			ok = true
		}
	}
	return ok
}

func (l *licence) activate(key string) error {
	l.mu.Lock()
	defer l.mu.Unlock()
	if cleanKey(key) == "" {
		return errors.New("Colle d'abord ta clé de licence.")
	}
	k := l.findKey(key)
	if k == "" {
		return errors.New("Cette clé n'est pas la bonne pour cet ordinateur. Vérifie qu'elle est complète, ou redemande-la avec le code affiché ici.")
	}
	if !l.write("licence.dat", k+"\n") {
		return errors.New("Impossible d'enregistrer la licence sur cet ordinateur.")
	}
	l.ok = true
	return nil
}

func (l *licence) mac(a, b int64) string {
	m := hmac.New(sha256.New, []byte(demoSalt+"|"+l.code))
	fmt.Fprintf(m, "%d|%d", a, b)
	return hex.EncodeToString(m.Sum(nil)[:12])
}

// demo relit la démo : début, dernière heure connue, déjà utilisée, pas modifiée à la main.
func (l *licence) demo() (start, last int64, used, good bool) {
	good = true
	for _, d := range l.dirs {
		b, err := os.ReadFile(filepath.Join(d, "demo.dat"))
		if err != nil {
			continue
		}
		f := strings.Fields(string(b))
		var s, t int64
		if len(f) == 3 {
			s, _ = strconv.ParseInt(f[0], 10, 64)
			t, _ = strconv.ParseInt(f[1], 10, 64)
		}
		if len(f) != 3 || !hmac.Equal([]byte(f[2]), []byte(l.mac(s, t))) {
			return 0, 0, true, false
		}
		if !used || s < start {
			start = s
		}
		if t > last {
			last = t
		}
		used = true
	}
	return
}

func (l *licence) saveDemo(start, last int64) bool {
	return l.write("demo.dat", fmt.Sprintf("%d %d %s\n", start, last, l.mac(start, last)))
}

func (l *licence) startDemo() error {
	l.mu.Lock()
	defer l.mu.Unlock()
	if _, _, used, _ := l.demo(); used {
		return errors.New("L'essai de 3 jours a déjà été utilisé sur cet ordinateur. Entre ta clé de licence.")
	}
	n := l.now().Unix()
	if !l.saveDemo(n, n) {
		return errors.New("Impossible de démarrer l'essai sur cet ordinateur.")
	}
	return nil
}

func (l *licence) state() licState {
	l.mu.Lock()
	defer l.mu.Unlock()
	st := licState{State: "non", Code: l.code}
	if !l.ok {
		for _, d := range l.dirs {
			if b, err := os.ReadFile(filepath.Join(d, "licence.dat")); err == nil && l.valid(string(b)) {
				l.ok = true
				break
			}
		}
	}
	if l.ok {
		st.State = "ok"
		return st
	}
	start, last, used, good := l.demo()
	st.Used = used
	if !used || !good {
		return st
	}
	real := l.now()
	n := real.Unix()
	if last > n { // horloge remise en arrière : on garde la dernière heure connue
		n = last
	}
	left := demoTime - time.Duration(n-start)*time.Second
	if left > 0 {
		st.State, st.Left = "demo", leftText(left)
		l.until = real.Add(left + graceTime)
		if n-last >= 60 {
			l.saveDemo(start, n)
		}
	} else if real.Before(l.until) { // la démo finit pendant qu'on joue : on ne coupe pas
		st.State, st.Left = "demo", "terminé"
	}
	return st
}

func (l *licence) open() bool { return l.state().State != "non" }

func leftText(d time.Duration) string {
	m := int(d.Minutes()) + 1
	switch {
	case m >= 1440:
		return fmt.Sprintf("%d j %d h", m/1440, m%1440/60)
	case m >= 60:
		return fmt.Sprintf("%d h %02d min", m/60, m%60)
	}
	return fmt.Sprintf("%d min", m)
}
