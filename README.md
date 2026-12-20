# Thaumaturge character creator

A desktop character creator for the rules in `Rules.pdf`. The Raylib editor
and terminal interface share the same C++20 creation and validation library.

## Build and launch

Install CMake 3.25+, a C/C++20 toolchain and desktop OpenGL development
libraries. On Linux, the default desktop build also needs development
headers for X11, XRandR, Xinerama, XCursor and Xi.

CMake looks for JsonCpp 1.9.5+ and Raylib 6 locally, then downloads and
verifies any missing dependency in the build directory. Raylib includes
GLFW. Neither a manual library install nor a Git submodule step is needed.

```sh
cmake -S . -B build
cmake --build build -j4
./build/thaumaturge_gui
```

Use `-DTHAUMATURGE_USE_SYSTEM_DEPS=OFF` to build the pinned versions even
when system packages are present. For an offline first build, supply
unpacked source trees using `-DFETCHCONTENT_SOURCE_DIR_JSONCPP=/path/to/jsoncpp`
and `-DFETCHCONTENT_SOURCE_DIR_RAYLIB=/path/to/raylib`. A CLI-only build
(`-DTHAUMATURGE_GUI=OFF`) skips Raylib and desktop dependencies.

The creator opens borderless at the desktop resolution. The interface is
designed for 1920×1080 and scales automatically through 3840×2160. Press
**F11** to switch between borderless and a resizable window. **Export JSON** is the
only persistence operation. All edits and undo history are in memory. Set
the destination path in the export dialog; the default is the current
directory and a filename based on the character's name. You can keep editing
after export. The application does not load characters or save drafts.

- **Navigation:** use the chapter bar, Back/Next or Alt+Left/Right.
  Complete each required choice to unlock later chapters. You can return
  to earlier chapters. Name the character and check the sheet in Review.
  Use Tab and Enter to focus and activate controls, the wheel to scroll,
  and Page Up/Down or Home/End over a list. Ctrl+Z/Y undo and redo.
  Ctrl+S opens export from Review. Escape dismisses a dialog or leaves a text field.
- **Choices:** choose race, gender and any racial gifts, then use minus
  and plus to move up to two points in the same Race & Attributes panel.
  In Class, scroll the ability tree independently of class choices. Pick three tenets
  and one connected ability. Invalidated choices clear instead of being
  replaced with defaults. Language choices appear with the race or class
  that grants them. In Traits & Skills, expand any combination of attribute
  headings or search across all of them. Skills sort alphabetically in each group.
  Choose 3–5 traits and distribute 22 ranks; automatic distribution spends
  only unused points. Required cantrip ranks are reserved and shown in Traits & Skills. You can return to finish spending ranks after composing class psalms.
- **Thaumaturgy → Psalms:** Add psalm starts an empty ordinary psalm.
  Enter an optional name beside Cancel, or leave it blank to use the
  automatic title. Names never change spell cost or uniqueness.
  Save psalm keeps it in the character JSON without using a class slot.
  Magus characters can mark up to five Grimoire entries for their next short rest. Class psalms and item bindings use the
  same component editor, with their own limits.
  Each delivery stage groups its controls and effects. Use its add button
  to see compatible effects, or use the Effects tray to choose a stage.
  Drag a delivery header to move its whole stage, or an effect title to reorder it or change its delivery; deleting a stage removes its
  effects. Theme lets you select appearance, form, motion, trail and sound
  independently without changing mechanics. Drag the caster and target
  to explore coverage.
- **Drakari:** choose one inherited element on Race. Heartfire is innate:
  it needs no psalm, spell slot or Uri. Only one manifestation can be
  maintained at a time, with no duration limit.
- **Artificing and Alchemy:** compose a binding or reuse a psalm design.
  Choose an endless enchantment, perpetual psalm or stable construct and
  configure its power, housing or controls. For endless enchantments,
  choose the vessel separately from the ley line connection. A limited
  supply can slow recharge even when the vessel is large enough. For a potion, pick an aspect,
  delivery, effect family and final outcome. Only outcomes compatible with the aspect and delivery are available. Batch size, rushed steps and Source substitution belong to crafting, not the recipe.
  Revise or remove saved plans at the bottom of their own workspace. Saved designs go
  in the same character JSON, not into starting inventory.
- **Equipment:** your pack is on the left, the bazaar on the right. Use
  the category seals to filter the open list of wares. Set the amount on a market card, then drag it to your pack or a storage heading. Inventory cards also have stack controls. Remove returns the full cost of an owned stack.
  Only basic, standard-material items can be purchased at creation.
  Matching Dwarven and Atlantean technology is shown for inspection only.
  Source, enchantments, prepared potions and advanced gear are for later play.
  Select gear to split, move, wear or inscribe a plain scroll. Auto-pack tries existing
  containers without relocating previously packed items. Loose items have
  a separate 3 EP pocket limit. Load above the carrying threshold is legal
  with disadvantage; invalid storage and budget errors prevent export.
- **Review:** the name and attributes stay visible while you scroll each of the four columns independently. Expand shortened entries, count skill diamonds (red for penalties), or click a section heading to edit it. Hover a skill here or in Traits & Skills for modifier sources.
- **Display settings:** change UI size, contrast and animation within the session.

See [Game rules](docs/game-rules.md) for page references, deterministic
adaptations, the CLI and the schema-54 JSON contract.

## Verification

```sh
ctest --test-dir build --output-on-failure
./build/thaumaturge --validate < hero.json
```

For graphical tests on Linux, install Python 3, Xvfb, xauth, xdotool and
scrot. Run on a dedicated display, not a working desktop:

```sh
xvfb-run -a -s '-screen 0 1920x1080x24' python3 tools/gui_smoke.py
```

Use `2560x1440x24` or `3840x2160x24` in place of `1920x1080x24` to test
fractional or double scaling. The script drives six independent character
creation routes, checks exports against the CLI
and prints the temporary folder containing screenshots. Set
`THAUMATURGE_BUILD` to a different binary directory to test an installed
pair of executables. For the library and CLI alone, configure with
`-DTHAUMATURGE_GUI=OFF` (CMake 3.20+).

## Third-party components

- [Raylib 6.0](https://github.com/raysan5/raylib/tree/dbc56a87da87d973a9c5baa4e7438a9d20121d28)
  and [JsonCpp 1.9.6](https://github.com/open-source-parsers/jsoncpp/tree/1.9.6):
  source URLs and SHA-256 checksums in [Dependencies.cmake](cmake/Dependencies.cmake).
- Liberation Sans and Liberation Serif: [SIL Open Font License](assets/fonts/LICENSE).
