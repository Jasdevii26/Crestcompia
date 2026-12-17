// SPDX-License-Identifier: GPL-3.0-or-later
//! Settings profiles for the Mods page's Switches tab: a named set of existing EshmelWeave.ini keys (profiles.json next to Cargo.toml, built
//! in) that a player switches on and off as one, like a mod. On writes the profile's values and keeps what those keys held before in
//! `launcher-profiles.json` in the run folder; off puts those values back (a key that was not there is removed again, so the runtime
//! default applies). A key the player changed by hand while the profile was on is left as the player set it. Two profiles that write
//! the same key can't be on together: the second one is refused until the first is off, so the values to put back stay right.

use crate::ini::Ini;
use crate::settings;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, HashMap};
use std::fs;
use std::io::ErrorKind;
use std::path::{Path, PathBuf};

#[cfg(not(test))]
const PROFILES_JSON: &str = include_str!("../profiles.json");
/// The tests run on a profile of their own (the built-in list may be empty); the built-in file is still checked (the_built_in_profiles_are_valid).
#[cfg(test)]
const PROFILES_JSON: &str = r#"{ "profiles": [ { "id": "test-60fps", "name": { "en": "60 FPS test" }, "keys": [
  { "section": "fefw", "key": "fps60", "value": "1" }, { "section": "fefw", "key": "output", "value": "1080p" },
  { "section": "nvn", "key": "dynres", "value": "true" }, { "section": "nvn", "key": "dynres_target", "value": "60" }, { "section": "dlss", "key": "upscaler", "value": "fsr3" } ] } ] }"#;

/// Profiles of earlier launchers that moved elsewhere: an entry of theirs in the state file is forgotten when it is read, and
/// EshmelWeave.ini is left as it is. Switching "60 FPS for ROG Ally" off put back what its keys held when it was switched on, often
/// nothing, so a player who had set those values since lost them all; Game settings > Profile now holds these settings (0.2.2).
const RETIRED: &[&str] = &["ally-60fps", "ally-battery"];
pub const STATE_FILE: &str = "launcher-profiles.json";

/// Sections Set up owns (settings.rs `owned`): a profile never writes them.
const SETUP_KEYS: &[(&str, &str)] = &[("fs", "*"), ("aoc", "*"), ("nvn", "shader_cache"), ("nvn", "bc7_cache")];

#[derive(Deserialize, Serialize, Clone, Debug)]
pub struct Key {
    pub section: String,
    pub key: String,
    pub value: String,
}

#[derive(Deserialize, Clone, Debug)]
struct Def {
    id: String,
    name: BTreeMap<String, String>,
    #[serde(default)]
    description: BTreeMap<String, String>,
    #[serde(default)]
    device: BTreeMap<String, String>,
    #[serde(default)]
    note: BTreeMap<String, String>,
    keys: Vec<Key>,
}

#[derive(Deserialize)]
struct Defs {
    profiles: Vec<Def>,
}

/// What `launcher-profiles.json` keeps for a profile that is on: each key's value before it (`None`: the key was not there), and the
/// value the profile wrote, so off works on what was written even after a launcher update changed or dropped the profile.
#[derive(Deserialize, Serialize, Default, Clone)]
struct Saved {
    before: BTreeMap<String, Option<String>>,
    #[serde(default)]
    wrote: BTreeMap<String, String>,
}

#[derive(Deserialize, Serialize, Default)]
struct State {
    #[serde(default)]
    on: BTreeMap<String, Saved>,
}

#[derive(Serialize)]
pub struct KeyView {
    pub section: String,
    pub key: String,
    pub value: String,
    /// What EshmelWeave.ini holds now (None: not set, the runtime default applies).
    pub current: Option<String>,
}

#[derive(Serialize)]
pub struct ProfileView {
    pub id: String,
    /// By language code; the page picks the launcher's language, else `en`.
    pub name: BTreeMap<String, String>,
    pub description: BTreeMap<String, String>,
    pub device: BTreeMap<String, String>,
    pub note: BTreeMap<String, String>,
    pub on: bool,
    /// On, but some keys no longer hold the profile's value (changed by hand, in Settings or in the F1 menu).
    pub changed: Vec<String>,
    /// Off, but EshmelWeave.ini already holds every value of the profile.
    pub matches: bool,
    pub keys: Vec<KeyView>,
}

fn full(k: &Key) -> String {
    format!("{}.{}", k.section.to_ascii_lowercase(), k.key.to_ascii_lowercase())
}

/// Values compared as the runtime reads them: case and spaces ignored, and the usual spellings of on and off taken as one.
fn same(a: &str, b: &str) -> bool {
    let norm = |s: &str| {
        let s = s.trim().to_ascii_lowercase();
        match s.as_str() {
            "1" | "true" | "on" | "yes" => "1".to_string(),
            "0" | "false" | "off" | "no" => "0".to_string(),
            _ => s,
        }
    };
    norm(a) == norm(b)
}

fn defs() -> Result<Vec<Def>, String> {
    let d: Defs = serde_json::from_str(PROFILES_JSON).map_err(|e| format!("profiles.json: {e}"))?;
    Ok(d.profiles)
}

fn valid(d: &Def) -> Result<(), String> {
    if d.id.is_empty() || !d.id.chars().all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_') {
        return Err(format!("profile id '{}' must be letters, digits, - and _", d.id));
    }
    if !d.name.contains_key("en") {
        return Err(format!("profile '{}' has no English name", d.id));
    }
    if d.keys.is_empty() {
        return Err(format!("profile '{}' has no keys", d.id));
    }
    for k in &d.keys {
        let s = k.section.to_ascii_lowercase();
        let key = k.key.to_ascii_lowercase();
        if SETUP_KEYS.iter().any(|(ss, kk)| *ss == s && (*kk == "*" || *kk == key)) {
            return Err(format!("profile '{}' writes [{}] {}, which Set up owns", d.id, k.section, k.key));
        }
    }
    Ok(())
}

fn state_path(dir: &Path) -> PathBuf {
    dir.join(STATE_FILE)
}

fn load_state(dir: &Path) -> Result<State, String> {
    let mut st: State = match fs::read_to_string(state_path(dir)) {
        Ok(t) => serde_json::from_str(&t).map_err(|e| format!("{STATE_FILE}: {e}"))?,
        Err(e) if e.kind() == ErrorKind::NotFound => return Ok(State::default()),
        Err(e) => return Err(format!("cannot read {STATE_FILE}: {e}")),
    };
    let before = st.on.len();
    st.on.retain(|id, _| !RETIRED.contains(&id.as_str()));
    if st.on.len() != before {
        let _ = save_state(dir, &st);   // best effort: a file that can't be written now is cleaned up the next time
    }
    Ok(st)
}

fn save_state(dir: &Path, st: &State) -> Result<(), String> {
    if st.on.is_empty() {
        return match fs::remove_file(state_path(dir)) {
            Err(e) if e.kind() != ErrorKind::NotFound => Err(format!("cannot remove {STATE_FILE}: {e}")),
            _ => Ok(()),
        };
    }
    let text = serde_json::to_string_pretty(st).map_err(|e| e.to_string())?;
    settings::write_atomic(&state_path(dir), &text)
}

fn read_ini(dir: &Path) -> Result<HashMap<String, String>, String> {
    let path = settings::game_ini(dir);
    match fs::read(&path) {
        Ok(b) => Ok(Ini::parse(&String::from_utf8_lossy(&b)).all().into_iter().collect()),
        Err(e) if e.kind() == ErrorKind::NotFound => Ok(HashMap::new()),
        Err(e) => Err(format!("cannot read {}: {e}", path.display())),
    }
}

pub fn list(dir: &Path) -> Result<Vec<ProfileView>, String> {
    let ini = read_ini(dir)?;
    let st = load_state(dir)?;
    let mut out = Vec::new();
    for d in defs()? {
        valid(&d)?;
        let on = st.on.contains_key(&d.id);
        let keys: Vec<KeyView> = d
            .keys
            .iter()
            .map(|k| KeyView { section: k.section.clone(), key: k.key.clone(), value: k.value.clone(), current: ini.get(&full(k)).cloned() })
            .collect();
        let holds = |k: &KeyView| k.current.as_deref().is_some_and(|c| same(c, &k.value));
        let changed = if on { keys.iter().filter(|k| !holds(k)).map(|k| format!("[{}] {}", k.section, k.key)).collect() } else { Vec::new() };
        let matches = !on && keys.iter().all(holds);
        out.push(ProfileView { id: d.id, name: d.name, description: d.description, device: d.device, note: d.note, on, changed, matches, keys });
    }
    // on, but no longer in this launcher's profiles.json: listed by its id so it can still be switched off
    let known: Vec<String> = out.iter().map(|p| p.id.clone()).collect();
    for (id, saved) in st.on.iter().filter(|(id, _)| !known.contains(id)) {
        let keys: Vec<KeyView> = saved
            .wrote
            .iter()
            .map(|(full, v)| {
                let (section, key) = full.split_once('.').unwrap_or(("", full));
                KeyView { section: section.into(), key: key.into(), value: v.clone(), current: ini.get(full).cloned() }
            })
            .collect();
        let changed = keys.iter().filter(|k| !k.current.as_deref().is_some_and(|c| same(c, &k.value))).map(|k| format!("[{}] {}", k.section, k.key)).collect();
        let name = [("en".to_string(), id.clone())].into();
        out.push(ProfileView { id: id.clone(), name, description: Default::default(), device: Default::default(), note: Default::default(), on: true, changed, matches: false, keys });
    }
    Ok(out)
}

/// Switches a profile on or off. Returns the keys left as the player set them when switching off (changed while it was on).
pub fn set(dir: &Path, id: &str, on: bool) -> Result<Vec<String>, String> {
    let all = defs()?;
    let mut st = load_state(dir)?;
    let ini = read_ini(dir)?;
    let edit = |section: &str, key: &str, value: Option<&str>| settings::Edit {
        file: "game".into(),
        section: section.to_string(),
        key: key.to_string(),
        value: value.unwrap_or_default().to_string(),
        remove: value.is_none(),
    };
    let mut kept = Vec::new();
    if on {
        let d = all.iter().find(|d| d.id == id).ok_or_else(|| format!("no profile '{id}'"))?;
        valid(d)?;
        // already on (an earlier write may have failed after the state was saved): write the values again, keep what was before
        if st.on.contains_key(id) {
            let edits: Vec<_> = d.keys.iter().map(|k| edit(&k.section, &k.key, Some(&k.value))).collect();
            return settings::apply(dir, &edits).map(|_| kept);
        }
        // another profile that is on and writes one of these keys: putting both back in the right order can't be promised
        for other in all.iter().filter(|o| o.id != id && st.on.contains_key(&o.id)) {
            if other.keys.iter().any(|ok| d.keys.iter().any(|k| full(k) == full(ok))) {
                let name = other.name.get("en").cloned().unwrap_or_else(|| other.id.clone());
                return Err(format!("'{name}' is on and changes some of the same settings: switch it off first."));
            }
        }
        let before = d.keys.iter().map(|k| (full(k), ini.get(&full(k)).cloned())).collect();
        let wrote = d.keys.iter().map(|k| (full(k), k.value.clone())).collect();
        // the state goes first: should the ini write fail, off still knows what to put back (and on again writes again)
        st.on.insert(id.to_string(), Saved { before, wrote });
        save_state(dir, &st)?;
        let edits: Vec<_> = d.keys.iter().map(|k| edit(&k.section, &k.key, Some(&k.value))).collect();
        settings::apply(dir, &edits)?;
    } else {
        let Some(saved) = st.on.get(id).cloned() else { return Ok(kept) };
        // what was written; a state file from before `wrote` was kept falls back to the profile's keys
        let wrote: BTreeMap<String, String> = if saved.wrote.is_empty() {
            all.iter().find(|d| d.id == id).map(|d| d.keys.iter().map(|k| (full(k), k.value.clone())).collect()).unwrap_or_default()
        } else {
            saved.wrote.clone()
        };
        let mut edits = Vec::new();
        for (f, value) in &wrote {
            let (section, key) = f.split_once('.').unwrap_or(("", f));
            if !ini.get(f).is_some_and(|c| same(c, value)) {
                kept.push(format!("[{section}] {key}"));
                continue;
            }
            let was = saved.before.get(f).cloned().flatten();
            edits.push(edit(section, key, was.as_deref()));
        }
        settings::apply(dir, &edits)?;
        st.on.remove(id);
        save_state(dir, &st)?;
    }
    Ok(kept)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tmp(tag: &str) -> PathBuf {
        let d = std::env::temp_dir().join(format!("crest-profiles-test-{}-{tag}", std::process::id()));
        let _ = fs::remove_dir_all(&d);
        fs::create_dir_all(&d).unwrap();
        d
    }

    fn ini(dir: &Path) -> String {
        fs::read_to_string(dir.join("EshmelWeave.ini")).unwrap()
    }

    #[test]
    fn the_built_in_profiles_are_valid() {
        let d: Defs = serde_json::from_str(include_str!("../profiles.json")).unwrap();
        let d = d.profiles;
        for p in &d {
            valid(p).unwrap();
        }
        let mut ids: Vec<_> = d.iter().map(|p| p.id.clone()).collect();
        ids.sort();
        ids.dedup();
        assert_eq!(ids.len(), d.len(), "profile ids must be unique");
    }

    #[test]
    fn on_then_off_puts_the_file_back() {
        let dir = tmp("roundtrip");
        let original = "; mine\n[fs]\nmods = mods\n\n[fefw]\n; 30 fps\nfps60 = 0\noutput = console\n";
        fs::write(dir.join("EshmelWeave.ini"), original).unwrap();
        set(&dir, "test-60fps", true).unwrap();
        let v = list(&dir).unwrap().into_iter().find(|p| p.id == "test-60fps").unwrap();
        assert!(v.on && v.changed.is_empty());
        let text = ini(&dir);
        assert!(text.contains("fps60 = 1") && text.contains("[dlss]") && text.contains("; mine"));
        assert!(dir.join(STATE_FILE).exists());
        let kept = set(&dir, "test-60fps", false).unwrap();
        assert!(kept.is_empty());
        let text = ini(&dir);
        assert!(text.contains("fps60 = 0") && text.contains("output = console") && text.contains("; 30 fps"));
        assert!(!text.contains("dynres_target") && !text.contains("upscaler"), "keys that were not there are removed: {text}");
        assert!(!dir.join(STATE_FILE).exists());
    }

    #[test]
    fn a_key_changed_while_on_is_left_as_the_player_set_it() {
        let dir = tmp("changed");
        fs::write(dir.join("EshmelWeave.ini"), "[fefw]\nfps60 = 0\n").unwrap();
        set(&dir, "test-60fps", true).unwrap();
        settings::apply(&dir, &[settings::Edit { file: "game".into(), section: "nvn".into(), key: "dynres_target".into(), value: "45".into(), remove: false }]).unwrap();
        let v = list(&dir).unwrap().into_iter().find(|p| p.id == "test-60fps").unwrap();
        assert_eq!(v.changed, vec!["[nvn] dynres_target".to_string()]);
        let kept = set(&dir, "test-60fps", false).unwrap();
        assert_eq!(kept, vec!["[nvn] dynres_target".to_string()]);
        let text = ini(&dir);
        assert!(text.contains("dynres_target = 45") && text.contains("fps60 = 0"));
    }

    #[test]
    fn on_again_after_a_failed_write_writes_the_values() {
        let dir = tmp("retry");
        fs::write(dir.join("EshmelWeave.ini"), "[fefw]\nfps60 = 0\n").unwrap();
        // the state says on but the ini was never written (a locked file, a crash between the two)
        let st = State { on: [("test-60fps".to_string(), Saved { before: [("fefw.fps60".to_string(), Some("0".to_string()))].into(), wrote: Default::default() })].into() };
        save_state(&dir, &st).unwrap();
        set(&dir, "test-60fps", true).unwrap();
        assert!(ini(&dir).contains("fps60 = 1"));
        let v = list(&dir).unwrap().into_iter().find(|p| p.id == "test-60fps").unwrap();
        assert!(v.on && v.changed.is_empty());
        set(&dir, "test-60fps", false).unwrap();
        assert!(ini(&dir).contains("fps60 = 0"));
    }

    #[test]
    fn a_profile_gone_from_this_launcher_can_still_be_switched_off() {
        let dir = tmp("orphan");
        fs::write(dir.join("EshmelWeave.ini"), "[fefw]\noutput = 1440p\n").unwrap();
        let st = State { on: [("old".to_string(), Saved { before: [("fefw.output".to_string(), Some("console".to_string()))].into(), wrote: [("fefw.output".to_string(), "1440p".to_string())].into() })].into() };
        save_state(&dir, &st).unwrap();
        let v = list(&dir).unwrap().into_iter().find(|p| p.id == "old").unwrap();
        assert!(v.on && v.changed.is_empty());
        set(&dir, "old", false).unwrap();
        assert!(ini(&dir).contains("output = console"));
        assert!(!dir.join(STATE_FILE).exists());
    }

    #[test]
    fn a_retired_profile_is_forgotten_and_the_file_kept() {
        let dir = tmp("retired");
        let original = "[fefw]\nfps60 = 1\n[dlss]\nupscaler = fsr3\n";
        fs::write(dir.join("EshmelWeave.ini"), original).unwrap();
        // switched on when these keys were not there: switching it off would have taken them out
        let st = State { on: [("ally-60fps".to_string(), Saved { before: [("fefw.fps60".to_string(), None), ("dlss.upscaler".to_string(), None)].into(), wrote: [("fefw.fps60".to_string(), "1".to_string()), ("dlss.upscaler".to_string(), "fsr3".to_string())].into() })].into() };
        save_state(&dir, &st).unwrap();
        assert!(list(&dir).unwrap().iter().all(|p| p.id != "ally-60fps"));
        assert!(!dir.join(STATE_FILE).exists());
        assert!(set(&dir, "ally-60fps", false).unwrap().is_empty());
        assert_eq!(ini(&dir), original);
    }

    #[test]
    fn values_compare_as_the_runtime_reads_them() {
        assert!(same("true", "1") && same(" ON ", "yes") && same("0", "false") && same("FSR3", "fsr3"));
        assert!(!same("1", "0"));
    }

    #[test]
    fn a_profile_matching_by_hand_shows_as_matching_not_on() {
        let dir = tmp("matches");
        let d = defs().unwrap().into_iter().find(|p| p.id == "test-60fps").unwrap();
        let mut text = String::new();
        for k in &d.keys {
            text += &format!("[{}]\n{} = {}\n", k.section, k.key, k.value);
        }
        fs::write(dir.join("EshmelWeave.ini"), text).unwrap();
        let v = list(&dir).unwrap().into_iter().find(|p| p.id == "test-60fps").unwrap();
        assert!(!v.on && v.matches);
    }

    #[test]
    fn setup_keys_are_refused() {
        let d = Def { id: "x".into(), name: [("en".to_string(), "X".to_string())].into(), description: Default::default(), device: Default::default(), note: Default::default(), keys: vec![Key { section: "fs".into(), key: "mods".into(), value: "m".into() }] };
        assert!(valid(&d).is_err());
    }
}
