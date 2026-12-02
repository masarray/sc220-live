# Third-party notices

SC220 Live project-owned code and assets are AGPL-3.0-only by owner authorization. All third-party ownership, licenses and notices remain in effect. See docs/FOSS_TRANSITION.md. Historical proprietary terms are not a new release policy.

## JUCE 8.0.14

JUCE 8.0.14 is dual-licensed; the intended FOSS path uses its AGPLv3 terms. Exact upstream 8.0.14 license and SDK terms reviewed: ASIO GPLv3 alternative, VST3 MIT. See LICENSES and docs/FOSS_P1_PROVENANCE.md; combined-work and corresponding-source obligations remain. JUCE remains owned by Raw Material Software Limited.

## Plus Jakarta Sans

Plus Jakarta Sans Regular and SemiBold are embedded in the user interface under
the SIL Open Font License 1.1. The complete text is retained at assets/fonts/OFL.txt; the two embedded binaries identify version 2.071 and OFL 1.1 in their internal name tables; see docs/FOSS_RELEASE_CANDIDATE.md.

## Lucide Icons

A focused subset of Lucide SVG icons is embedded under the ISC licence. The
complete text is stored at `assets/icons/LUCIDE_LICENSE.txt`.

## External ArSonKuPik VST3 v0.5.26 (proprietary dependency)

The obsolete embedded ASK-P source snapshot and private gitlink are removed from this candidate. Smart Enhancer uses an independently installed ArSonKuPik VST3, which is described as proprietary by its upstream repository. Do not include it in a FOSS binary distribution unless the applicable rights and source obligations are resolved. Default host CI does not fetch this binary. A separately opted-in manual compatibility run can exercise it without distributing it. The MIT ArSonKuPik browser extension is a different product.

## VB-Audio VB-CABLE standard

The FOSS host-only portable does not include VB-CABLE. Historical Windows installers may include the standard VB-Audio VB-CABLE driver as an optional component. VB-CABLE is developed, owned, and distributed by VB-Audio
Software under its donationware model. The installer bundle uses the official
`VBCABLE_Driver_Pack45.zip`, verifies a reviewed SHA-256 and the Windows
Authenticode/catalogue signatures, and embeds `VBCABLE_Setup_x64.exe` unchanged.

End users can identify VB-CABLE as a VB-Audio product and remain free to donate
or purchase a licence if they find it useful:

- Product and download information: https://vb-audio.com/Cable/
- Donation/licensing: https://shop.vb-audio.com/en/win-apps/11-vb-cable.html

VB-CABLE is a separate product. Inclusion does not imply sponsorship,
endorsement, support, or affiliation between VB-Audio and SC220 Live, Tutorial
Mas Ari, MasArray, or Recording Tech. The public bundle does not include
VB-CABLE A+B or C+D.

## ArSonEQ, ArSonComp and ArSonVerb sibling VST3 bundles (P16 engineering preview)

The three standalone plugin bundles are independently published and offered
under AGPL-3.0. ArSonEQ M3.1 is an **unmerged engineering prerelease**;
ArSonComp v0.2.0 and ArSonVerb v1.0.1 are sibling product versions.
The P16 Windows preview fetches immutable release assets using SHA256, includes
the sibling repository source and licence provenance, and loads them as ordinary
VST3 modules via the SC220 audio host. They are not compiled into the SC220
executable, do not share source with the ASIO real-time callback, and retain
their own copyright and licence notices.

- ArSonEQ: https://github.com/masarray/arson-eq/tree/1f9513d75faea306e06bafd7b68119d4b8bef276
- ArSonComp: https://github.com/masarray/arson-comp/tree/0a039ef6d340e26aa01a62df3670f74da1f03a12
- ArSonVerb: https://github.com/masarray/arsonverb/releases/tag/v1.0.1

**Distribution review needed**: the SC220 host is undergoing an AGPL transition,
while each independent VST3 is AGPL-3.0. Separate plugin source and licence
notices do not automatically resolve every potential combined-work/copyright
issue. Before stable or commercial redistribution, obtain a documented
licensing determination/exception as appropriate. This integration is for
explicitly labelled engineering preview and hardware testing only.

## Reverb-SIS rotary renderer (development integration only)

`live/ReverbSisGraphiteSkin.h` originates from ArSonMix commit cc1e1b3fda62e3e5e1ea16a955424381c01f300b, blob 86575a1ae0ede7565533fafd2fe1762e1d0d7990, SPDX AGPL-3.0-only. The body, lighting equations, LED geometry and pointer drawing are preserved; a knob-only cache accessor avoids constructing the unrelated faceplate. Source: https://github.com/masarray/arsonmix/blob/cc1e1b3fda62e3e5e1ea16a955424381c01f300b/engine/builtin_fx/ReverbSisGraphiteSkin.h . This direct source integration is distinct from independently loaded VST3 bundles. Do not distribute a proprietary combined binary until the rights holder has documented the applicable licence/exception or the combined work satisfies applicable terms. No release authorization is implied by the development change.

## Inter

Inter is licensed under SIL OFL 1.1; see `assets/fonts/INTER_LICENSE.txt`. All three embedded fonts identify version 4.001 (git-9221beed3) and OFL 1.1 in their name tables.
