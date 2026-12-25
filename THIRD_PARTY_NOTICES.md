# Notices

A game made with Zengine has Zengine and Loom in it. Both are licensed under the AGPL-3.0-only, whose
whole text is `LICENSE`:

| What | Copyright | Its source |
|---|---|---|
| Zengine | Copyright (c) 2026 Joshua DeMoss | https://github.com/Krealsion/Zengine |
| Loom | Copyright (c) 2026 Joshua DeMoss | https://github.com/Krealsion/Loom |

Zengine carries two things others made, each under its own licence:

| What | Licence | Where it is | Licence text |
|---|---|---|---|
| SDL3 3.2.8, Copyright (C) 1997-2025 Sam Lantinga | zlib | `third_party/SDL3` | `third_party/SDL3/LICENSE.txt` |
| Basic, Copyright (c) 2011-2014 Sorkin Type Co, with Reserved Font Name 'Basic' | SIL Open Font License 1.1 | `third_party/Basic` | `third_party/Basic/OFL.txt` |

Some of SDL3's headers (`SDL_egl.h` and the `SDL_opengl*` ones) hold OpenGL and EGL declarations
from the Khronos Group and Mesa. Their notices are at the top of each part of those files.

The Basic font is also built into every program made with Zengine. A game that is handed out has
SDL3 beside it, and this file and each licence it names in its `licences` folder.
