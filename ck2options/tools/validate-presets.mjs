#!/usr/bin/env node
// Validates the shipped keybinding presets and the labels overlay.
// No dependencies. Usage:
//   node tools/validate-presets.mjs [action-table.h]
// The action table defaults to the embedded snapshot of the 107 built-in actions
// (101 GUI + 6 engine). Pass ck2keybind_action_table.h to validate against a live
// generated header instead.

import { readFileSync, readdirSync } from "node:fs"
import { dirname, join, resolve } from "node:path"
import { fileURLToPath } from "node:url"

const TOGGLE_CHORD = "F10"

// [id, group, label, defaultChord, kind]
const EMBEDDED_ACTIONS = [
    ["AgreeButton.shortcut", "multiple", "Agree Button", "ENTER", "kGui"],
    ["CenterOK.shortcut", "DefaultPopup", "Center OK", "ENTER", "kGui"],
    ["ConsiderationButton.shortcut", "multiple", "Consideration Button", "SPACE", "kGui"],
    ["DeclineButton.shortcut", "multiple", "Decline Button", "ESCAPE", "kGui"],
    ["Exit.shortcut", "multiple", "Exit", "ESCAPE", "kGui"],
    ["GOTO.shortcut", "multiple", "GOTO", "G", "kGui"],
    ["Message_Cancel.shortcut", "EventWindowCharacter", "Message Cancel", "ESCAPE", "kGui"],
    ["Message_Ok.shortcut", "multiple", "Message Ok", "ENTER", "kGui"],
    ["NextButton.shortcut", "TUTORIAL_WINDOW_1", "Next Button", "", "kGui"],
    ["NextChapter.shortcut", "multiple", "Next Chapter", "", "kGui"],
    ["NextLevel.shortcut", "TUTORIAL_END_OF_CHAPTER", "Next Level", "", "kGui"],
    ["OK.shortcut", "multiple", "OK", "ENTER", "kGui"],
    ["ally_shield.shortcut", "small_ally_order_entry", "Ally shield", "F1", "kGui"],
    ["assault.shortcut", "province > siege_window", "Assault", "C", "kGui"],
    ["back.shortcut", "landing_page_expansion", "Back", "ESCAPE", "kGui"],
    ["back_button.shortcut", "game_rules_window", "Back button", "ESCAPE", "kGui"],
    ["button_close.shortcut", "multiple", "Button close", "ESCAPE", "kGui"],
    ["button_embarked.shortcut", "multiple", "Button embarked", "V", "kGui"],
    ["button_next.shortcut", "hints_splash_screen", "Button next", "ESCAPE", "kGui"],
    ["button_raise_levy.shortcut", "province", "Button raise levy", "Z", "kGui"],
    ["button_raise_ships.shortcut", "province", "Button raise ships", "C", "kGui"],
    ["cancel_button.shortcut", "multiple", "Cancel button", "ESCAPE", "kGui"],
    ["close.shortcut", "ledger", "Close", "ESCAPE", "kGui"],
    ["close_button.shortcut", "multiple", "Close button", "ESCAPE", "kGui"],
    ["closebutton.shortcut", "main > toolpane > chat_window", "Closebutton", "ESCAPE", "kGui"],
    ["dibandallbutton.shortcut", "multi_unitpanel", "Dibandallbutton", "SHIFT+X", "kGui"],
    ["disbandbutton.shortcut", "multiple", "Disbandbutton", "X", "kGui"],
    ["execute.shortcut", "multiple", "Execute", "C", "kGui"],
    ["icon_topbar_back.shortcut", "main", "Icon topbar back", "B", "kGui"],
    ["icon_topbar_court.shortcut", "main", "Icon topbar court", "F3", "kGui"],
    ["icon_topbar_factions.shortcut", "main", "Icon topbar factions", "F8", "kGui"],
    ["icon_topbar_laws.shortcut", "main", "Icon topbar laws", "F4", "kGui"],
    ["icon_topbar_military.shortcut", "main", "Icon topbar military", "F6", "kGui"],
    ["icon_topbar_plots.shortcut", "main", "Icon topbar plots", "F7", "kGui"],
    ["icon_topbar_religion.shortcut", "main", "Icon topbar religion", "F9", "kGui"],
    ["icon_topbar_technology.shortcut", "main", "Icon topbar technology", "F5", "kGui"],
    ["kill_list_shield.shortcut", "kill_list_entry", "Kill list shield", "F1", "kGui"],
    ["loadtoshipbutton.shortcut", "multiple", "Loadtoshipbutton", "V", "kGui"],
    ["mapmode_coalitions.shortcut", "main > minimap > mapmodes", "Mapmode coalitions", "J", "kGui"],
    ["mapmode_culture.shortcut", "multiple", "Mapmode culture", "T", "kGui"],
    ["mapmode_defacto_counties.shortcut", "country_selection_panel > lobby > top_window", "Mapmode defacto counties", "F", "kGui"],
    ["mapmode_defacto_duchies.shortcut", "country_selection_panel > lobby > top_window", "Mapmode defacto duchies", "I", "kGui"],
    ["mapmode_defacto_kingdoms.shortcut", "country_selection_panel > lobby > top_window", "Mapmode defacto kingdoms", "O", "kGui"],
    ["mapmode_dejureempires.shortcut", "main > minimap > mapmodes", "Mapmode dejureempires", "P", "kGui"],
    ["mapmode_diplo.shortcut", "main > minimap > mapmodes", "Mapmode diplo", "E", "kGui"],
    ["mapmode_directvassals.shortcut", "main > minimap > mapmodes", "Mapmode directvassals", "F", "kGui"],
    ["mapmode_duchies.shortcut", "main > minimap > mapmodes", "Mapmode duchies", "I", "kGui"],
    ["mapmode_dynasties.shortcut", "main > minimap > mapmodes", "Mapmode dynasties", "S", "kGui"],
    ["mapmode_economy.shortcut", "main > minimap > mapmodes", "Mapmode economy", "U", "kGui"],
    ["mapmode_epidemics.shortcut", "main > minimap > mapmodes", "Mapmode epidemics", "K", "kGui"],
    ["mapmode_governments.shortcut", "multiple", "Mapmode governments", "H", "kGui"],
    ["mapmode_kingdoms.shortcut", "main > minimap > mapmodes", "Mapmode kingdoms", "O", "kGui"],
    ["mapmode_opinions.shortcut", "main > minimap > mapmodes", "Mapmode opinions", "D", "kGui"],
    ["mapmode_players.shortcut", "multiple", "Mapmode players", "L", "kGui"],
    ["mapmode_realms.shortcut", "multiple", "Mapmode realms", "W", "kGui"],
    ["mapmode_religion.shortcut", "multiple", "Mapmode religion", "R", "kGui"],
    ["mapmode_revoltrisk.shortcut", "main > minimap > mapmodes", "Mapmode revoltrisk", "A", "kGui"],
    ["mapmode_terrain.shortcut", "multiple", "Mapmode terrain", "Q", "kGui"],
    ["mapmode_trade_zones.shortcut", "main > minimap > mapmodes", "Mapmode trade zones", "G", "kGui"],
    ["member_shield.shortcut", "society_member_entry", "Member shield", "F1", "kGui"],
    ["mergebutton.priority_shortcut", "multi_unitpanel", "Mergebutton (priority)", "G", "kGui"],
    ["minimap_characters.shortcut", "main > menu_area", "Minimap characters", "PERIOD", "kGui"],
    ["minimap_findprov.shortcut", "main > menu_area", "Minimap findprov", "SHIFT+SLASH", "kGui"],
    ["minimap_ledger.shortcut", "main > menu_area", "Minimap ledger", "COMMA", "kGui"],
    ["minimap_zoomin.shortcut", "main > menu_area", "Minimap zoomin", "PAGE_UP", "kGui"],
    ["minimap_zoomout.shortcut", "main > menu_area", "Minimap zoomout", "PAGE_DOWN", "kGui"],
    ["new_ruler_shield.shortcut", "succession", "New ruler shield", "F1", "kGui"],
    ["newunitbutton.shortcut", "multiple", "Newunitbutton", "B", "kGui"],
    ["next.shortcut", "multiple", "Next", "2", "kGui"],
    ["next_province.shortcut", "build_buildings_view", "Next province", "N", "kGui"],
    ["next_wonder_button.shortcut", "wonder_view", "Next wonder button", "N", "kGui"],
    ["nudge_check.shortcut", "nudge_window", "Nudge check", "SPACE", "kGui"],
    ["nudge_down.shortcut", "nudge_window", "Nudge down", "PAGE_DOWN", "kGui"],
    ["nudge_mapmode.shortcut", "nudge_window", "Nudge mapmode", "T", "kGui"],
    ["nudge_rotation_minus.shortcut", "nudge_window", "Nudge rotation minus", "Q", "kGui"],
    ["nudge_rotation_minus_minus.shortcut", "nudge_window", "Nudge rotation minus minus", "R", "kGui"],
    ["nudge_rotation_plus.shortcut", "nudge_window", "Nudge rotation plus", "E", "kGui"],
    ["nudge_rotation_plus_plus.shortcut", "nudge_window", "Nudge rotation plus plus", "F", "kGui"],
    ["nudge_save.shortcut", "nudge_window", "Nudge save", "MINUS", "kGui"],
    ["nudge_up.shortcut", "nudge_window", "Nudge up", "PAGE_UP", "kGui"],
    ["nudge_x_minus.shortcut", "nudge_window", "Nudge x minus", "A", "kGui"],
    ["nudge_x_plus.shortcut", "nudge_window", "Nudge x plus", "D", "kGui"],
    ["nudge_z_minus.shortcut", "nudge_window", "Nudge z minus", "S", "kGui"],
    ["nudge_z_plus.shortcut", "nudge_window", "Nudge z plus", "W", "kGui"],
    ["nudge_zero.shortcut", "nudge_window", "Nudge zero", "END", "kGui"],
    ["prev.shortcut", "multiple", "Prev", "1", "kGui"],
    ["prev_province.shortcut", "build_buildings_view", "Prev province", "B", "kGui"],
    ["previous_wonder_button.shortcut", "wonder_view", "Previous wonder button", "B", "kGui"],
    ["proceed_button.shortcut", "succession", "Proceed button", "ESCAPE", "kGui"],
    ["province_toggle_siege.shortcut", "province", "Province toggle siege", "Z", "kGui"],
    ["remove_unit_from_selection_button.shortcut", "short_unitpanel", "Remove unit from selection button", "V", "kGui"],
    ["reorganizebutton.shortcut", "multi_unitpanel", "Reorganizebutton", "B", "kGui"],
    ["save.shortcut", "menu > menu_save", "Save", "ENTER", "kGui"],
    ["single_player.shortcut", "main_menu_view", "Single player", "ESCAPE", "kGui"],
    ["society_bloodline_shield.shortcut", "society_bloodline_entry", "Society bloodline shield", "F1", "kGui"],
    ["splitinhalfbutton.priority_shortcut", "unitpanel", "Splitinhalfbutton (priority)", "S", "kGui"],
    ["splitinhalfbutton.shortcut", "short_unitpanel", "Splitinhalfbutton", "N", "kGui"],
    ["toggle_looter_button.shortcut", "unitpanel", "Toggle looter button", "L", "kGui"],
    ["topbar_ruler_portrait.shortcut", "main", "Topbar ruler portrait", "F2", "kGui"],
    ["topbar_ruler_shield.shortcut", "main", "Topbar ruler shield", "F1", "kGui"],
    ["waroverview_close.shortcut", "waroverview", "Waroverview close", "ESCAPE", "kGui"],
    ["engine.camera.up", "Engine", "Camera up", "", "kEngineHold"],
    ["engine.camera.down", "Engine", "Camera down", "", "kEngineHold"],
    ["engine.camera.left", "Engine", "Camera left", "", "kEngineHold"],
    ["engine.camera.right", "Engine", "Camera right", "", "kEngineHold"],
    ["engine.screenshot", "Engine", "Screenshot", "F11", "kEngineTap"],
    ["engine.map_export", "Engine", "Map export", "", "kEngineTap"],
]

const MAX_CHORD_BYTES = 48
const MODIFIER_ORDER = ["CTRL", "ALT", "SHIFT"]
const NAMED_KEY_NAMES = [
    "ESCAPE",
    "ENTER",
    "SPACE",
    "TAB",
    "BACKSPACE",
    "DEL",
    "INSERT",
    "HOME",
    "END",
    "PAGE_UP",
    "PAGE_DOWN",
    "LEFT",
    "RIGHT",
    "UP",
    "DOWN",
    "KP_ENTER",
    "MINUS",
    "EQUALS",
    "LEFT_BRACKET",
    "RIGHT_BRACKET",
    "BACKSLASH",
    "SEMICOLON",
    "APOSTROPHE",
    "GRAVE",
    "COMMA",
    "PERIOD",
    "SLASH",
]
const KEY_NAMES = new Set([
    ..."ABCDEFGHIJKLMNOPQRSTUVWXYZ".split(""),
    ..."0123456789".split(""),
    ...Array.from({ length: 12 }, (_item, index) => `F${index + 1}`),
    ...NAMED_KEY_NAMES,
])

const validateChord = (input, toggle = TOGGLE_CHORD) => {
    if (Buffer.byteLength(input, "utf8") > MAX_CHORD_BYTES) {
        return { ok: false, error: "invalid chord: too long (max 48 bytes)" }
    }
    if (input === "") {
        return { ok: true, chord: "" }
    }
    const tokens = input.split("+")
    const keyToken = tokens[tokens.length - 1]
    if (keyToken === "") {
        return { ok: false, error: "invalid chord: a key is required after the modifiers" }
    }
    const seen = new Set()
    let lastPosition = -1
    for (let index = 0; index < tokens.length - 1; index += 1) {
        const token = tokens[index]
        if (token === "") {
            return { ok: false, error: "invalid chord: a key is required after the modifiers" }
        }
        if (!MODIFIER_ORDER.includes(token)) {
            return { ok: false, error: `invalid chord: unknown modifier '${token}'` }
        }
        if (seen.has(token)) {
            return { ok: false, error: `invalid chord: modifier '${token}' repeated` }
        }
        const position = MODIFIER_ORDER.indexOf(token)
        if (position < lastPosition) {
            return { ok: false, error: "invalid chord: expected order CTRL+ALT+SHIFT+KEY" }
        }
        seen.add(token)
        lastPosition = position
    }
    if (MODIFIER_ORDER.includes(keyToken)) {
        if (seen.has(keyToken)) {
            return { ok: false, error: `invalid chord: modifier '${keyToken}' repeated` }
        }
        return { ok: false, error: "invalid chord: a key is required after the modifiers" }
    }
    if (!KEY_NAMES.has(keyToken)) {
        if (/^[a-z]$/.test(keyToken)) {
            return {
                ok: false,
                error: `invalid chord: unknown key '${keyToken}' (key names are uppercase; SHIFT+${keyToken.toUpperCase()} is a chord)`,
            }
        }
        return { ok: false, error: `invalid chord: unknown key '${keyToken}'` }
    }
    if (toggle !== "" && input === toggle) {
        return { ok: false, error: `reserved: '${toggle}' is the menu toggle` }
    }
    return { ok: true, chord: input }
}

const parseActionHeader = (path) => {
    const text = readFileSync(path, "utf8")
    const start = text.indexOf("kActions[kActionCount] = {")
    if (start < 0) {
        throw new Error(`kActions table not found in ${path}`)
    }
    const end = text.indexOf("};", start)
    const body = text.slice(start, end)
    const pattern =
        /\{\s*"([^"]+)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*ActionKind::(\w+),\s*(?:true|false),\s*\d+,\s*\d+,\s*\d+,\s*\d+\s*\}/g
    const rows = [...body.matchAll(pattern)].map(match => [match[1], match[2], match[3], match[4], match[7]])
    if (rows.length === 0) {
        throw new Error(`no action rows parsed from ${path}`)
    }
    return rows
}

const isPlainObject = value => value !== null && typeof value === "object" && !Array.isArray(value)
const hasOwn = (object, key) => Object.prototype.hasOwnProperty.call(object, key)
const isAscii = text => /^[\x00-\x7F]*$/.test(text)
const nonEmptyString = value => typeof value === "string" && value.trim() !== ""

const args = process.argv.slice(2)
let tableArg = null
for (let index = 0; index < args.length; index += 1) {
    if (args[index] === "--table") {
        tableArg = args[index + 1] ?? null
        index += 1
    } else if (!args[index].startsWith("--")) {
        tableArg = args[index]
    }
}

const repoRoot = resolve(dirname(fileURLToPath(import.meta.url)), "..")
const presetsDir = join(repoRoot, "presets")

const result = { errors: [], warnings: [] }
const fail = message => result.errors.push(message)

let actionRows = EMBEDDED_ACTIONS
let tableSource = "embedded snapshot"
if (tableArg !== null) {
    try {
        actionRows = parseActionHeader(resolve(process.cwd(), tableArg))
        tableSource = resolve(process.cwd(), tableArg)
        if (actionRows.length !== EMBEDDED_ACTIONS.length) {
            result.warnings.push(
                `action table has ${actionRows.length} actions; embedded snapshot has ${EMBEDDED_ACTIONS.length}`
            )
        }
    } catch (error) {
        fail(`action table: ${error.message}`)
    }
}

const actions = actionRows.map(([id, group, label, defaultChord, kind]) => ({ id, group, label, defaultChord, kind }))
const actionsById = new Map(actions.map(action => [action.id, action]))
const actionsByLowerId = new Map(actions.map(action => [action.id.toLowerCase(), action.id]))
const knownGroups = new Set(actions.map(action => action.group))

console.log(`action table: ${tableSource} (${actions.length} actions)`)

let presetFiles
let labelFile = null
try {
    const entries = readdirSync(presetsDir)
    presetFiles = entries.filter(name => name.endsWith(".json") && name !== "labels.json").sort()
    if (entries.includes("labels.json")) {
        labelFile = "labels.json"
    } else {
        fail("presets/labels.json is missing")
    }
} catch (error) {
    fail(`cannot read presets directory: ${error.message}`)
    presetFiles = []
}

for (const required of ["traditional.json", "ck3-wasd.json"]) {
    if (!presetFiles.includes(required)) {
        fail(`presets/${required} is missing`)
    }
}

const seenPresetIds = new Map()

const validatePresetFile = fileName => {
    const path = join(presetsDir, fileName)
    const text = readFileSync(path, "utf8")
    const errors = []
    const localFail = message => errors.push(`${fileName}: ${message}`)
    if (!isAscii(text)) {
        localFail("file is not ASCII")
    }
    let data
    try {
        data = JSON.parse(text)
    } catch (error) {
        localFail(`malformed JSON: ${error.message}`)
        result.errors.push(...errors)
        return
    }
    if (!isPlainObject(data)) {
        localFail("top level must be an object")
        result.errors.push(...errors)
        return
    }
    if (data.version !== 1) {
        localFail(`version must be 1 (got ${JSON.stringify(data.version)})`)
    }
    const baseName = fileName.replace(/\.json$/, "")
    if (!nonEmptyString(data.id)) {
        localFail("id is required")
    } else {
        if (!/^[A-Za-z0-9_.-]+$/.test(data.id)) {
            localFail(`id '${data.id}' has invalid characters`)
        }
        if (data.id !== baseName) {
            localFail(`id '${data.id}' does not match file name '${baseName}'`)
        }
        if (seenPresetIds.has(data.id)) {
            localFail(`duplicate preset id '${data.id}' (also in ${seenPresetIds.get(data.id)})`)
        } else {
            seenPresetIds.set(data.id, fileName)
        }
    }
    if (!nonEmptyString(data.name)) {
        localFail("name is required")
    }
    if (!nonEmptyString(data.description)) {
        localFail("description is required")
    }
    if (!isPlainObject(data.bindings)) {
        localFail("bindings must be an object")
        result.errors.push(...errors)
        return
    }

    const bindings = data.bindings
    const bindingIds = Object.keys(bindings)
    let boundCount = 0
    let unboundCount = 0
    let changedCount = 0
    const presetBoundIds = new Set()

    for (const actionId of bindingIds) {
        const chord = bindings[actionId]
        if (typeof chord !== "string") {
            localFail(`binding '${actionId}' must be a string chord`)
            continue
        }
        const action = actionsById.get(actionId)
        if (!action) {
            const caseHint = actionsByLowerId.get(actionId.toLowerCase())
            localFail(
                caseHint
                    ? `unknown action '${actionId}' (case differs from '${caseHint}')`
                    : `unknown action '${actionId}'`
            )
            continue
        }
        const validation = validateChord(chord)
        if (!validation.ok) {
            localFail(`binding '${actionId}' = '${chord}': ${validation.error}`)
            continue
        }
        if (chord === "") {
            unboundCount += 1
        } else {
            boundCount += 1
            presetBoundIds.add(actionId)
        }
        if (chord !== action.defaultChord) {
            changedCount += 1
        }
    }

    const effective = new Map()
    for (const action of actions) {
        const chord = hasOwn(bindings, action.id) ? bindings[action.id] : action.defaultChord
        if (typeof chord === "string" && chord !== "") {
            effective.set(action.id, chord)
        }
    }

    const byChord = new Map()
    for (const [actionId, chord] of effective) {
        if (!byChord.has(chord)) byChord.set(chord, [])
        byChord.get(chord).push(actionId)
    }
    const duplicates = []
    const introduced = []
    const defaultOnly = []
    for (const [chord, ids] of byChord) {
        if (ids.length < 2) continue
        const isIntroduced = ids.some(id => presetBoundIds.has(id))
        duplicates.push({ chord, ids, isIntroduced })
        if (isIntroduced) introduced.push({ chord, ids })
        else defaultOnly.push({ chord, ids })
    }

    console.log(
        `${fileName}: id=${data.id ?? "?"}, ${bindingIds.length} bindings (${boundCount} bound, ${unboundCount} unbound, ${changedCount} differ from default)`
    )
    console.log(`  chord grammar + action ids: ${errors.length === 0 ? "OK" : "FAILED"}`)
    if (errors.length > 0) {
        for (const message of errors) {
            console.log(`    ERROR ${message}`)
            result.errors.push(message)
        }
    }
    if (introduced.length === 0) {
        console.log("  preset-introduced duplicate chords: none")
    } else {
        console.log(`  preset-introduced duplicate chords: ${introduced.length}`)
        for (const group of introduced) {
            const message = `duplicate chord '${group.chord}' introduced by preset: ${group.ids.join(", ")}`
            console.log(`    ERROR ${message}`)
            result.errors.push(`${fileName}: ${message}`)
        }
    }
    console.log(`  duplicate chords among untouched defaults: ${defaultOnly.length} (expected, vanilla shares keys)`)
    for (const group of defaultOnly) {
        console.log(`    ${group.chord} (${group.ids.length}): ${group.ids.join(", ")}`)
    }
}

if (presetFiles) {
    for (const fileName of presetFiles) {
        validatePresetFile(fileName)
    }
}

if (labelFile !== null) {
    const path = join(presetsDir, labelFile)
    const text = readFileSync(path, "utf8")
    const labelErrors = []
    const localFail = message => {
        const text = `presets/${labelFile}: ${message}`
        labelErrors.push(text)
        result.errors.push(text)
    }
    if (!isAscii(text)) {
        localFail("file is not ASCII")
    }
    let data = null
    try {
        data = JSON.parse(text)
    } catch (error) {
        localFail(`malformed JSON: ${error.message}`)
    }
    if (data !== null) {
        if (!isPlainObject(data)) {
            localFail("top level must be an object")
        } else {
            if (data.version !== 1) {
                localFail(`version must be 1 (got ${JSON.stringify(data.version)})`)
            }
            if (!isPlainObject(data.labels)) {
                localFail("labels must be an object")
            } else {
                let labeled = 0
                for (const [actionId, entry] of Object.entries(data.labels)) {
                    if (!actionsById.has(actionId)) {
                        localFail(`unknown action '${actionId}' in labels`)
                        continue
                    }
                    labeled += 1
                    if (typeof entry === "string") {
                        if (entry.trim() === "") localFail(`label for '${actionId}' is empty`)
                        continue
                    }
                    if (!isPlainObject(entry)) {
                        localFail(`label for '${actionId}' must be a string or an object`)
                        continue
                    }
                    if (!nonEmptyString(entry.label)) {
                        localFail(`label for '${actionId}' is missing a non-empty 'label'`)
                    }
                    if (entry.description !== undefined && !nonEmptyString(entry.description)) {
                        localFail(`label for '${actionId}' has an empty 'description'`)
                    }
                    if (entry.group !== undefined && !nonEmptyString(entry.group)) {
                        localFail(`label for '${actionId}' has an empty 'group'`)
                    }
                    for (const key of Object.keys(entry)) {
                        if (!["label", "description", "group"].includes(key)) {
                            localFail(`label for '${actionId}' has unknown field '${key}'`)
                        }
                    }
                }
                const unlabeled = [...actionsById.keys()].filter(id => !hasOwn(data.labels, id))
                const missingFallback = unlabeled.filter(id => actionsById.get(id).label.trim() === "")
                if (missingFallback.length > 0) {
                    localFail(`actions without overlay or table fallback label: ${missingFallback.join(", ")}`)
                }
                console.log(
                    `${labelFile}: ${labeled}/${actions.length} actions labeled, ${unlabeled.length} use the action table fallback label (all non-empty: ${missingFallback.length === 0})`
                )
            }
            if (data.groups !== undefined) {
                if (!isPlainObject(data.groups)) {
                    localFail("groups must be an object")
                } else {
                    for (const [groupKey, heading] of Object.entries(data.groups)) {
                        if (!knownGroups.has(groupKey)) {
                            localFail(`unknown group '${groupKey}' in groups`)
                        }
                        if (!nonEmptyString(heading)) {
                            localFail(`group heading for '${groupKey}' is empty`)
                        }
                    }
                    console.log(`${labelFile}: ${Object.keys(data.groups).length} group headings`)
                }
            }
        }
    }
    if (labelErrors.length > 0) {
        console.log(`${labelFile}: FAILED`)
        for (const message of labelErrors) {
            console.log(`    ERROR ${message}`)
        }
    }
}

if (result.warnings.length > 0) {
    for (const message of result.warnings) {
        console.log(`WARN ${message}`)
    }
}

if (result.errors.length > 0) {
    console.log(`FAIL: ${result.errors.length} error(s)`)
    process.exitCode = 1
} else {
    console.log("PASS: presets and labels are valid; no preset-introduced duplicate chords")
}
