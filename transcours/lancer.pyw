"""Lanceur de Transcours (sans fenêtre noire), utilisable depuis n'importe quel dossier."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.chdir(os.path.dirname(os.path.abspath(__file__)))

from transcours.app import main  # noqa: E402

main()
