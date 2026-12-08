//go:build !windows

package main

import "fmt"

// Layers Pack est fait pour Windows ; ailleurs seul le moteur (testé) est compilé.
func main() { fmt.Println("Layers Pack fonctionne sous Windows.") }
