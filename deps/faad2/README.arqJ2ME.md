# FAAD2 in arqJ2ME

From FAAD2 2.11.4 (https://github.com/knik0/faad2, `faad2-2.11.4.tar.gz` of the release's tag, SHA-256
`ee479ccbae4a8387ab696e6f21a481bd83fe3881471cafa81b4ae59d7d3aed43`), under GPL-2.0-or-later (`COPYING`).

Code from FAAD2 is copyright (c) Nero AG, www.nero.com

Only the decoder's files that AAC-LC and HE-AAC need are here. Two were changed, in December 2026:

- `libfaad/common.h`: `DISABLE_PS` leaves out parametric stereo.
- `libfaad/fixed.h`: `FAAD_PLAIN_C` leaves out the 32-bit ARM assembly, so every machine makes the same samples.
