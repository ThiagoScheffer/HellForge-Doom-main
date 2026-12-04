# Vanilla M16 — WCF module 1

Host: native Chaingun (key 4), shared bullets. Unlocks from an eligible map-placed Chaingun pickup when WCF and this module are enabled. Original and M16 can be selected without dropping either. Native firing state, damage, ammo behavior and original game callbacks remain authoritative. This presentation-first port maps the existing host firing states to the supplied three distinct firing images, plus idle. M16AE0 and M16FIREB are preserved in the archive but not currently used. The optional sound uses the existing named-sound bank; if unavailable or the existing enhanced sound option is off, native audio plays.

The original package uses DECORATE with randomized animation/attack branches and a custom puff. These are deliberately not ported in 1.0. The original world pickup icon is reused by the modern HUD, not a new map actor. This keeps the complexity Low for the first foundation module.

Assets were copied byte-for-byte from the supplied VanillaM16.zip inner vm16.pk3 (six PNGs and two OGGs). Filenames are normalized and SNDINFO references the full audio path; DECORATE is omitted. See CREDITS.md and ASSET_SHA256.txt. No explicit redistribution permission supplied; verify before publishing.
