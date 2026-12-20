# JSON Support Plan

## Goal

Let the Vulkan engine load the JavaScript engine's JSON data files, so a game
can be ported file by file. XML stays supported: JSON is an additional format,
dispatched by file extension.

## Scope

Supported (10 files):

| JavaScript engine file | Vulkan-side loader |
| --- | --- |
| `data/objects/2d/menu/menuListTable.json` | `CManagerBase::LoadListTable()` via `CMenuMgr` |
| `data/objects/2d/objectDataList/dataListTable.json` | `CManagerBase::LoadListTable()` via `CObjectDataMgr` |
| `data/objects/3d/objectDataList/dataListTable.json` | `CManagerBase::LoadListTable()` via `CObjectDataMgr` |
| `data/objects/2d/physics/physicsListTable.json` | `CManagerBase::LoadListTable()` via `CPhysicsWorldMgr2D` |
| `data/objects/strategy/strageyListTable.json` | `CManagerBase::LoadListTable()` via `CStrategyMgr` / `CStrategyLoader` |
| `data/sound/soundListTable.json` | `CManagerBase::LoadListTable()` via `CSoundMgr` |
| `data/objects/2d/menu/menu_action.json` | `CMenuMgr::loadMenuAction()` |
| `data/textures/fonts/fontList.json` | `CFontMgr::load()` |
| `data/settings/controllerMapping.json` | `CActionMgr::loadFromFile()` |
| `data/settings/settings.json` | `CSettings::loadFromXML()` (dispatches to JSON) |

Out of scope, by your decision:

- `data/settings/usersettings.json` - the JavaScript save file; Vulkan player
  choices live in `data/saves/save.xml` through `CSaveFile`.
- `data/shaders/shader.json` - Vulkan compiles shaders to committed `.spv`
  files at build time and picks pipelines through object data; there is no
  runtime shader program/attribute table to load.

## Principles

- Keep existing public interfaces; dispatch inside them by extension
  (`.json` vs everything else). No game code needs two call paths.
- Existing script bindings already take file paths, so scripts get JSON for
  free; no new bindings are needed.
- Read JSON through `NGenFunc::FileToBuf()`, which counts the load, so the
  startup loading bar stays correct.
- Convert JSON immediately into the existing engine structs. Never store a
  JSON document in sprites, object data, strategies, settings, or anything
  touched per frame.
- Validate strictly like the XML helpers do: required keys, types, ranges,
  and finite floats. Throw `NExcept::CCriticalException` naming the file and
  the field path (for example
  `controllerMapping.json:keyboardMapping.playerVisible[2].componetId`).
- Accept JavaScript's quirks verbatim: the `componetId` misspelling, string
  booleans (`"true"`/`"false"`), and its key names.

## Key Format Differences to Handle

- List tables: JSON is `{ "(group)": [ "file", ... ] }`; XML is
  `<listTable><groupList groupName="(group)"><file path="..."/>`.
- `fontList.json` has an array root; each entry is
  `{ "name", "file", "filter?" }`. XML groups fonts under `<fonts>` with a
  `<listGroup name>`.
- `controllerMapping.json` nests `keyboardMapping` / `mouseMapping` /
  `gamepadMapping`, each with `playerHidden` / `playerVisible` arrays.
  JavaScript key names differ from Vulkan's: `ENTER` is `RETURN`,
  `SHIFT LEFT` is `LEFT SHIFT`.
- JavaScript `stickDeadZone` is a 0-1 fraction (`0.3`); Vulkan stores a
  percentage (`30`).
- `settings.json` contains browser-only fields (`canvasStyle`,
  `docBodyStyle`, `dynamicResize`, `centerInWnd`, `cull`,
  `depthStencilBuffer`, `targetBuffer`, `stats`, `game`). Most have no
  Vulkan equivalent and are ignored; the overlapping fields are the two
  resolutions and the gamepad dead zone.
- JSON has no comments. Trailing commas are errors.

## Code Shape

```cpp
// utilities/jsonparsehelper.h
namespace NJsonParseHelper
{
    using Json = nlohmann::json;

    // Read a JSON file through NGenFunc::FileToBuf() so it counts as a load
    Json openFile( const std::string & filePath );

    // Strict accessors. Each throws NExcept::CCriticalException naming the
    // file and the field path on a missing key, wrong type, or bad range.
    const Json & getMember( const Json & json, const char * pKey, const std::string & context );
    void checkMembers( const Json & json, std::initializer_list<const char *> allowed, const std::string & context );
    std::string getString( const Json & json, const char * pKey, const std::string & context );
    int getInt( const Json & json, const char * pKey, int minValue, int maxValue, const std::string & context );
    float getFloat( const Json & json, const char * pKey, float minValue, float maxValue, const std::string & context );
    bool getBool( const Json & json, const char * pKey, bool defaultValue, const std::string & context );
}
```

Dispatch keeps the current code intact:

```cpp
void CManagerBase::LoadListTable( const std::string & filePath )
{
    if( isJSONFile( filePath ) )
        LoadListTableFromJSON( filePath );
    else
        LoadListTableFromXML( filePath );   // current body, unchanged
}
```

## Phases

### Phase 1 - JSON helper and list tables

- Add the JSON dependency (see Suggestions) and
  `utilities/jsonparsehelper.{h,cpp}`.
- Add `LoadListTableFromJSON()` to `CManagerBase`, keeping the XML body as
  `LoadListTableFromXML()`.
- This covers all six list tables in the table above: menu, 2D/3D object
  data, physics, strategy, and sound.
- Update `library/AGENTS.md` (load count and list-table notes) in the same
  phase.
- Test: point each manager at a JSON copy of its current XML list table and
  verify the same groups load. Check duplicate group names, a group value
  that isn't an array of strings, malformed JSON, and that
  `NGenFunc::GetLoadCount()` advances once per JSON file.

### Phase 2 - Menu actions and fonts

- Add a JSON branch to `CMenuMgr::loadMenuAction()`.
- Add a JSON branch to `CFontMgr::load()`: array root, `(font)` as the
  default texture group when none is given.
- `fontList.json`'s `filter` has no Vulkan equivalent (filtering is chosen
  per draw by object data), so it is accepted and ignored, or rejected for
  an unknown value - see Open Questions.
- Update `library/AGENTS.md`.
- Test: open the pause menu with `menu_action.json`; render text with the
  fonts from `fontList.json`; compare the startup load count.

### Phase 3 - Input mapping and static settings

- Add a JSON branch to `CActionMgr::loadFromFile()` with JavaScript key-name
  aliases and `"true"`/`"false"` string booleans.
- Add a JSON branch to `CSettings` for the fields it shares with
  `settings.json`: display resolution, device resolution, and the gamepad
  dead zone (fraction to percentage).
- Update `library/AGENTS.md` and, if the template's data format changes,
  `gameTemplate/AGENTS.md`.
- Test: bindings work from `controllerMapping.json`; rebinding and saving
  still round-trip through `save.xml`; `settings.json` gives the expected
  window size, 2D design size, and dead zone; VSync and MSAA still come from
  their Vulkan settings.

### Phase 4 (optional) - Template data in JSON

- Only if you want it: convert some or all of the template's XML list tables,
  settings, fonts, and action mapping to JSON and delete their XML originals.
  Nothing is deleted without your approval, and XML support stays either way.
- Update the game template documentation and `LOAD_FILE_COUNT` in
  `CStartUpState` if the loaded file set changes.

## Suggestions

- Vendor `nlohmann/json` as an unmodified single header in a sibling folder
  (`../json/single_include/nlohmann/json.hpp`), added to
  `library/CMakeLists.txt` as a SYSTEM include, the way VMA is. It is
  header-only, works with MSVC, GCC, and MinGW, and needs no new link
  libraries. Unlike VMA, it is new third-party code, so it needs your
  approval.
- Alternative: a small hand-written strict JSON parser in
  `library/utilities/`, no new dependency. More code to own, and string
  escapes/unicode/numbers are easy to get subtly wrong; I recommend
  nlohmann.
- Set `JSON_USE_IMPLICIT_CONVERSIONS=0` so conversions are explicit, and use
  `contains()` / `at()` / `get<T>()`, never `operator[]` on a const document.
- Keep all JSON handling at load time; nothing JSON touches a frame loop.
- Do not translate JSON into an in-memory `XMLNode` tree - add explicit JSON
  loaders instead.
- Do not add JSON bindings to AngelScript now; the existing path-based
  bindings already reach the JSON loaders.

## Open Questions

1. Do you approve adding `nlohmann/json` as a vendored dependency, and where
   should it live? Or do you prefer a hand-written parser?
2. Should both XML and JSON stay supported permanently, or should the
   template's data eventually become JSON-only?
3. Unknown JSON keys: throw (strict), or warn and ignore (more forgiving for
   ports)?
4. `settings.json`: ignore the browser-only fields silently, warn, or throw?
   Do you also want Vulkan-only settings (`projection`, `backbuffer VSync`,
   `antiAliasing`, `sound`) accepted as optional JSON keys?
5. `controllerMapping.json` has a `version`; JavaScript drops players' saved
   key bindings when it changes. Do you want that invalidation in Vulkan too,
   or keep the current saved-binding merge?
6. Font `filter` (`LINEAR`/`NEAREST`): ignore it, since Vulkan filters per
   draw, or throw on anything but those two values?
7. Gamepad dead zone: JavaScript `0.3` means 30%; confirm the fraction to
   percentage conversion.
8. Later, do you want JSON support for the save file as well, to port
   JavaScript's `localStorage` saves? It is out of scope now.
