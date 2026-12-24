Wii loose UI overlays
=====================

These files are copied into data/assets on Wii, outside assets.pak. Keeping
them loose lets the Wii build use the exact PS2 assets.pak unchanged.

gui/buttons_wii.png
   4x4 control-prompt atlas used by ControlIcon.cpp. Generated with
   scripts/make_wii_buttons_atlas.py from Kenney Input Prompts 1.5A
   (Nintendo Wii set), released under CC0 by Kenney (www.kenney.nl).
   Cells: 1, 2, A, B, D-Pad, L, R, -, +, Z, X, Y, C, ZL, ZR, Home.
