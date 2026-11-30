# Changelog

## 0.1.0, 30 Nov 2026: renamed Kawanami V2, new panel (look only)

* **Renamed** from "Unofficial Ripples V2" to **Kawanami V2** (the name shown in Logic is "particledots: Kawanami V2"). The plug-in ID (`URv2`, manufacturer `Ptdt`) and the plug-in's version are unchanged, so Logic and saved projects find it as before. The installer and INSTALL.txt remove the old "Unofficial Ripples V2" copy (same ID). "Unofficial Ripples" (the first plug-in) is not touched.
* **New panel**, "gold sections" look from the Anamnesis plug-in (0.3.1): black panel, gold hairline frames (INPUTS, FM, FILTER, OUTPUT, HINT), cream knob caps in gold range arcs, blue lamps for what is on or chosen, the title in Marcellus between two ornament lines, flow lines for how the signal really runs. Fixed size 760 x 668 (no zoom menu). The fixed artwork is a stored picture; only the curve, the two lamp rows, the FM bar, the hint text and the value texts are redrawn 30 times a second, and only when they change.
* Nothing about the sound or the controls changed: the same 15 controls (ids, order, ranges, defaults, menu lists), the same texts and hover texts, click-a-number-to-type and double-click-to-reset as before. LP VCA LEVEL is now dimmed when OUTPUT is not LOW-PASS (it already had no effect then). The frequency read-out says "1.00 kHz" at 1000 Hz instead of "1000 Hz".
* Fonts (Space Grotesk, Marcellus; SIL Open Font Licence, texts in `fonts/` and in the download) are built into the plug-in.
* New check program (`check/Check.cpp`, run by the build on Linux) with golden files made from the code before the restyle.
* **Not verified:** how the new panel looks and behaves in Logic on a real Mac. Checked by the build only.
