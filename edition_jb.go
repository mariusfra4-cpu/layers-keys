//go:build jb

package main

// version de JB Praise (go build -tags jb) : le crayon ✎ de la bibliothèque renomme les sons
const canRename = true

// corbeille : effacement définitif ; un son jeté est retiré de l'intérieur de son pack SF2
const fullDelete = true

// editionTag : ajouté au numéro de version affiché (on voit tout de suite quelle version tourne)
const editionTag = " JB"
