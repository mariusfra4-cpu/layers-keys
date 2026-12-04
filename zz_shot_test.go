package main

import (
	"image"
	"image/color"
	"image/png"
	"os"
	"testing"
)

func TestZZShotScale(t *testing.T) {
	u, _, _ := newTestUI(t, "")
	for i, b := range []int{iGrand, iPad, iLead, iBass} {
		u.loadSource(i, SrcCfg{Kind: "builtin", Builtin: b})
	}
	c := NewCanvasScaled(WinW, WinH, 1.35)
	SharedTextRenderer().Attach(c)
	u.Draw(c)
	img := image.NewRGBA(image.Rect(0, 0, c.PW, c.PH))
	for i, p := range c.Pix {
		img.Set(i%c.PW, i/c.PW, color.RGBA{uint8(p >> 16), uint8(p >> 8), uint8(p), 255})
	}
	f, _ := os.Create("/tmp/claude-0/-home-user-layers-keys/cfafc8e2-8a26-55cc-91ff-7215b6d5b4cb/scratchpad/v13/s135.png")
	png.Encode(f, img)
	f.Close()
}
