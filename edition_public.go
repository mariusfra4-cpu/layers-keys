//go:build !jb

package main

// version vendue aux clients : les noms des sons ne se changent pas
const canRename = false

// corbeille : le fichier part dans la Corbeille de l'ordinateur (récupérable), un pack SF2 n'est pas modifié
const fullDelete = false

// editionTag : ajouté au numéro de version affiché (on voit tout de suite quelle version tourne)
const editionTag = ""
