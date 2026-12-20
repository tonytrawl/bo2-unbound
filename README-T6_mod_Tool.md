# Making a BO2 mod with T6U Tool Kit

T6U Tool Kit brings the T6 Mod Tool and the archive editor into one Windows app. Use **Mods** to build something for Project Unbound. Use **Home** to look inside a map, preview a model or edit a sound bank.

[Installing local mods](README.md#local-mods-and-mod-manager) · [T6U Tool Kit downloads](https://github.com/Unbound-Project/T6U-ToolKit/releases)

The [Preview 8.2 download](https://github.com/Unbound-Project/T6U-ToolKit/releases/tag/v3.0.0-preview.8.2) and source are in a private repository. Sign in with a GitHub account that has access. If you already have the Windows ZIP, you can follow this guide without signing in.

## Your first mod

Extract the Windows x64 ZIP and run **T6U Tool Kit.exe** on Windows 10 or 11. No Python or OAT installation is needed. You can make a loose mod without opening a fastfile.

1. Click **Mods → Create Mod**. For this example, name the folder `my_first_mod`.
2. Open **Manifest**, enter the display name and description, then save.
3. Choose **Auto-run Script** to run your script when the mod loads. Put your startup code in `main()`.
4. Press **F7** to check the script, then save. Click **Refresh + Validate** to check the whole folder.
5. Choose **Open Mod Folder** and copy `my_first_mod` to `sd:/unbound/content/mods/`.
6. Open Mod Manager in Project Unbound and select your mod.

The finished folder should look like this.

```text
sd:/unbound/content/mods/my_first_mod/
├── modload.txt
├── scripts/
└── custom_scripts/
```

If your mod doesn't appear, check for an extra folder left over from extracting a ZIP. Open `my_first_mod` and you should see `modload.txt` right away.

## Which script button do I use?

| If you want to… | Choose | The file goes in |
| --- | --- | --- |
| Run `main()` when your mod starts | Auto-run Script | `custom_scripts/` |
| Replace an asset that the game requests by name | Register Script | `scripts/` |

A registered script can load without running anything. If you expected something to happen at startup, check which folder you used. Keep the original asset path when replacing a game script.

## Editing an existing project

Choose **Mods → Edit Mod** and select the folder with `modload.txt`. Click a file in the tree to edit it. **Save** keeps a backup of the previous project file in `.t6u-backups`. **Save As** writes a separate copy. **Alt+Home** takes you back to the Mods start page.

**Convert PC Mod** writes a separate folder. Read its report before testing. PC-only engine calls and unsupported assets may still need work.

**Build zone** is optional. It collects supported project files into an editable `.zone`. Keep using the loose folder for Mod Manager, especially if you rely on automatic startup scripts.

## Looking inside game files

- **Fastfiles** — Open a decoded `.zone` directly. For Wii U v148 fastfiles, Preview 8.2 automatically reads your own 32-byte binary `studio-v148.key` beside `T6U Tool Kit.exe`. You can also use an existing Studio profile or pick a key for one session. Keep your key private and share only the original ZIP. Save writes a new `.zone`, so keep the original `.ff`.
- **Models** — Select an XModel, click **Link IPAK** and enable **Show textures**. Keep the matching base split archives beside the map's IPAK. **Materials** shows which images the viewer could match.
- **Textures** — Export the original first. A matching DDS can replace the top mip of a supported image.
- **Sound banks** — Open a `.sabl` or `.sabs` and double-click a row to play it. Replacements use 16-bit PCM WAV.

For archive editing, supported formats and build steps, see the [Tool Kit README](https://github.com/Unbound-Project/T6U-ToolKit#readme).

Created by [tonytrawl](https://github.com/tonytrawl). This independent community project is unaffiliated with Activision, Treyarch, Nintendo and Cemu.
