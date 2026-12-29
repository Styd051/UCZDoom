# UCZDoom

**UCZDoom** — *Ultimate Console ZDoom* — is [UZDoom][uzdoom], the modern source port for **DOOM**, with native support for the console versions of the game. It was called UZDoom-64 at first.

It reads the files of each game as they are, without converting them, and plays them as they were. All that UZDoom does is still there: every game it supports, its mods, its OpenGL and Vulkan renderers, dynamic lighting, 3D floors, and all its options.

| Game | State |
|---|---|
| **DOOM 64** | in progress, on the branch [`doom64`](https://github.com/Styd051/UCZDoom/tree/doom64): the version sold today by Nightdive Studios, with the look and the rules of its Kex engine |
| **PSX DOOM** and **PSX Final DOOM** | planned, once DOOM 64 is stable |

UCZDoom does not come with any game. For DOOM 64, buy it (Steam, GOG or another PC store): the engine needs `DOOM64.WAD`, `Doom64.kpf` and `DOOMSND.DLS`, in the same folder. How it works, and how far it is, is written in [docs/doom64](docs/doom64/README.md) (in French).

## 🙏 Acknowledgments

UCZDoom would not be possible without the work of many people. We extend our immense gratitude to:

* **id Software** for creating the original DOOM and releasing its source code.
* **Marisa Heit** for her foundational work on ZDoom, and **Christoph Oelckers** for his work on GZDoom.
* **The UZDoom team**, for the engine this one is based on.
* **Midway** and **Nightdive Studios** for DOOM 64.
* **Samuel Villarreal** for Doom64EX, and **Team GEC** and **Erick194** for DOOM64-RE and DZDoom.
* The countless modders, mappers, and artists in the DOOM community who continue to create amazing content.
* All the contributors who have submitted code, reported bugs, and helped improve the project over the years.

The **UCZDoom logo** and the **UCZDoom icon** were made by **Styd051**. The letters DOOM in the logo and the letter D of the icon are those of the original DOOM logo, which belongs to id Software.

The **GEC logo**, shown in the credits of DOOM 64 to thank Team GEC, belongs to **Team GEC**. The **UZDoom logo**, shown there too, was designed by **Carlos "Cardboard Marty" Sanchez**, copyrighted to the UZDoom Team, and licensed under **Creative Commons BY-SA 4.0**.

The **UZDoom Icon**, still used by the Linux and macOS files of this repository, was designed by **Carlos "Cardboard Marty" Sanchez**, copyrighted to the UZDoom Team, and licensed under **Creative Commons BY-SA 4.0**.

See the [CONTRIBUTORS](CONTRIBUTORS) file for a full list of code contributors, and [docs/doom64/legal](docs/doom64/legal/provenance.md) for where each part of the DOOM 64 support comes from.

## 📄 Legal

UCZDoom is licensed under the **GNU General Public License (GPL) version 3 or any later version (GPLv3+)**.

This program is distributed in the hope that it will be useful, but **WITHOUT ANY WARRANTY**. See the GNU General Public License for more details.

You can view the full license text here: <https://www.gnu.org/licenses/>

**Copyrights:**
* Copyright 1993-1996 id Software
* Copyright 1999-2016 Marisa Heit
* Copyright 2002-2016 Christoph Oelckers
* Copyright 2017-2025 GZDoom Maintainers and Contributors
* Copyright 2025-2026 UZDoom Maintainers and Contributors
* Copyright 2026 UCZDoom Contributors

UCZDoom is not affiliated with id Software, Bethesda, ZeniMax, Nightdive Studios or the UZDoom team. DOOM is a trademark of id Software LLC.

## 🛠️ Building

UCZDoom is built as UZDoom is: please see its [wiki][gh_wiki] for a full list of dependencies and detailed instructions ([Linux][gh_linux] / [Windows][gh_windows] / [MacOS][gh_apple]). Only Windows has been tested so far.

What is specific to UZDoom (its news, its forum, its translations) is found on its own [page][uzdoom] and on [zdoom.org][home].

[uzdoom]: https://github.com/UZDoom/UZDoom/
[home]: https://zdoom.org/

[gh_wiki]: https://github.com/UZDoom/UZDoom/wiki/
[gh_linux]: https://github.com/UZDoom/UZDoom/wiki/Compilation#linux
[gh_windows]: https://github.com/UZDoom/UZDoom/wiki/Compilation#windows
[gh_apple]: https://github.com/UZDoom/UZDoom/wiki/Compilation#macos
