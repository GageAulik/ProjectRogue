# Game typography

Cinzel is used for inscription-style headings and navigation; Crimson Text SemiBold is used for body copy, descriptions, statistics and smaller labels. Both are original, unmodified Google Fonts downloads under the SIL Open Font License 1.1. Their complete copyright and license notices are retained here and staged beside the packaged executable in its Licenses folder.

| Typeface | Official source | SHA-256 |
| --- | --- | --- |
| Cinzel, default regular instance of the original variable font | https://github.com/google/fonts/tree/main/ofl/cinzel | F4D83D34D1F6C741193E4ACF4B3DFF9531E5A67B6AA65228D00A7DB72A4E0F34 |
| Crimson Text SemiBold | https://github.com/google/fonts/tree/main/ofl/crimsontext | 802E84000740FEC2A9FBE0AE09B6B6811BD86A78A0173B15D44450A1530E9410 |

Downloaded 2026-09-11. The font files are imported as inline FontFace assets beneath `/Game/Art/Fonts`. The HUD owns runtime UFont wrappers and strong FontFace references; no system font installation or external font file is needed to play.

Run `Scripts/import_fonts.py` with Unreal's `-ExecutePythonScript` editor mode, which initializes Slate before importing. The Python commandlet with NullRHI does not initialize the font renderer and cannot import these font faces in UE 5.8.
