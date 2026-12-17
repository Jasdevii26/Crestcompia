//! Shared saves: a save folder ([fs] save_dir) that a cloud folder (Google Drive, OneDrive, Dropbox, Syncthing ...) keeps the same on
//! several PCs. Two PCs playing at once would each write their own saves and the sync would keep only one of them, so while the game
//! runs from this launcher a small file, `eshmelweave-in-use.json`, sits in the save folder with this PC's name and a time it renews every
//! minute. Play on another PC whose cloud folder shows that file, renewed less than STALE ago, is refused with the PC's name.
//! A file that is not renewed (the PC crashed, lost power or went offline) stops counting after STALE by itself. The file is removed
//! when the game ends. On only with the launcher's "Saves shared between PCs" setting (launcher.json shared_saves); off by default.
//! The game ignores the file: it reads only the `.meta` files under the save folder (runtime/src/services/fs.cpp collect_saves).

use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::{Duration, SystemTime, UNIX_EPOCH};

use serde::{Deserialize, Serialize};

pub const FILE: &str = "eshmelweave-in-use.json";
/// The file's name before the fork was renamed Eshmel Weave: read too, never written.
const LEGACY_FILE: &str = "crest-in-use.json";
/// How often the file is renewed while the game runs.
const BEAT: u64 = 60;
/// A file not renewed for this long no longer counts (also covers a few minutes of clock difference between the PCs and the time a
/// cloud folder takes to sync).
pub const STALE: u64 = 5 * 60;

#[derive(Serialize, Deserialize, Clone, Default, Debug, PartialEq)]
#[serde(default)]
pub struct Lock {
    /// The PC's name (COMPUTERNAME / the host name), shown to the player.
    pub device: String,
    /// A random id this launcher install keeps in its config folder (device-id.txt): two PCs with the same name (every Steam Deck is
    /// "steamdeck") still tell each other apart. Empty in a file without one: then the name decides.
    pub id: String,
    /// Seconds since 1970 when the game started.
    pub started_at: u64,
    /// Seconds since 1970 when the file was last renewed.
    pub beat_at: u64,
}

fn now() -> u64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0)
}

/// Whether a file name in the save folder is the in-use file, its temporary file, or a cloud folder's conflict copy of it
/// ("crest-in-use (1).json", "crest-in-use-PC.json"): none of them are saves, and none go into a backup.
pub fn is_lock_file(name: &str) -> bool {
    let n = name.trim_start_matches('.').to_ascii_lowercase();
    // crest-in-use: the name before the fork was renamed Eshmel Weave (a test build's file left in a save folder is not saves either)
    (n.starts_with("eshmelweave-in-use") || n.starts_with("crest-in-use")) && (n.ends_with(".json") || n.ends_with(".json.tmp"))
}

/// This PC as other PCs will see it in the file.
#[derive(Clone, Debug, PartialEq)]
pub struct Me {
    pub device: String,
    pub id: String,
}

fn host_name() -> String {
    let from_env = std::env::var("COMPUTERNAME").or_else(|_| std::env::var("HOSTNAME")).unwrap_or_default();
    let name = if !from_env.trim().is_empty() {
        from_env
    } else {
        fs::read_to_string("/proc/sys/kernel/hostname").or_else(|_| fs::read_to_string("/etc/hostname")).unwrap_or_default()
    };
    let name = name.trim();
    if name.is_empty() { "unknown PC".into() } else { name.into() }
}

/// This PC: its name, and the install's random id from `config_dir`/device-id.txt (made the first time). Without a config folder
/// the id is empty and the name alone decides.
pub fn me(config_dir: Option<&Path>) -> Me {
    let id = config_dir
        .and_then(|d| {
            let p = d.join("device-id.txt");
            if let Some(id) = fs::read_to_string(&p).ok().map(|t| t.trim().to_string()).filter(|t| !t.is_empty()) {
                return Some(id);
            }
            use std::hash::{BuildHasher, Hasher};
            let mut h = std::collections::hash_map::RandomState::new().build_hasher(); // randomly seeded per process
            h.write_u128(SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_nanos()).unwrap_or(0));
            h.write_u32(std::process::id());
            let id = format!("{:016x}", h.finish());
            fs::create_dir_all(d).ok()?;
            fs::write(&p, &id).ok()?;
            Some(id)
        })
        .unwrap_or_default();
    Me { device: host_name(), id }
}

fn same_device(l: &Lock, me: &Me) -> bool {
    if !l.id.is_empty() && !me.id.is_empty() {
        return l.id == me.id;
    }
    l.device.trim().eq_ignore_ascii_case(me.device.trim())
}

/// The lock another PC holds on the save folder at `at`, or None (no file, this PC's own, unreadable, or not renewed for STALE).
pub fn holder(root: &Path, me: &Me, at: u64) -> Option<Lock> {
    // a PC still on a launcher from before the rename marks the folder with crest-in-use.json: that counts too
    // (each file on its own: this PC's own or a stale one in the first never hides a fresh one in the other)
    [FILE, LEGACY_FILE].iter().find_map(|f| {
        let l: Lock = serde_json::from_slice(&fs::read(root.join(f)).ok()?).ok()?;
        if same_device(&l, me) {
            return None;
        }
        // a time ahead of ours (the other PC's clock is fast) counts as fresh up to STALE ahead; further ahead it is a wrong clock
        let fresh = if l.beat_at > at { l.beat_at - at < STALE } else { at - l.beat_at < STALE };
        fresh.then_some(l)
    })
}

/// Err with the reason when another PC is playing on these saves.
pub fn check(root: &Path, me: &Me) -> Result<(), String> {
    let at = now();
    match holder(root, me, at) {
        None => Ok(()),
        Some(l) => {
            let ago = at.saturating_sub(l.beat_at) / 60;
            let seen = if ago == 0 { "less than a minute ago".to_string() } else if ago == 1 { "1 minute ago".to_string() } else { format!("{ago} minutes ago") };
            Err(format!(
                "The saves are in use on {} (last seen {seen}). Close the game there and let the cloud folder finish syncing, then press Play again. If {} is already closed, Play works again by itself {} minutes after it was last seen.",
                l.device,
                l.device,
                STALE / 60
            ))
        }
    }
}

fn write(root: &Path, l: &Lock) -> Result<(), String> {
    fs::create_dir_all(root).map_err(|e| format!("Could not create {}: {e}", root.display()))?;
    // written under another name first, so the cloud folder never syncs half a file
    let tmp = root.join(format!(".{FILE}.tmp"));
    fs::write(&tmp, serde_json::to_vec_pretty(l).unwrap_or_default()).map_err(|e| e.to_string())?;
    fs::rename(&tmp, root.join(FILE)).map_err(|e| {
        let _ = fs::remove_file(&tmp);
        e.to_string()
    })
}

/// Removes the file when it is this PC's (never another PC's, which may have started since).
fn release(root: &Path, me: &Me) {
    let p = root.join(FILE);
    let mine = fs::read(&p).ok().and_then(|b| serde_json::from_slice::<Lock>(&b).ok()).is_some_and(|l| same_device(&l, me));
    if mine {
        let _ = fs::remove_file(p);
    }
}

/// The lock held while the game runs: renewed every BEAT seconds by a thread, removed when dropped.
pub struct Held {
    root: PathBuf,
    me: Me,
    stop: Arc<AtomicBool>,
    thread: Option<std::thread::JoinHandle<()>>,
}

impl Held {
    /// Writes the file and starts renewing it. Also when the first write fails (a cloud client or an antivirus holding the old file
    /// for a moment): the thread then tries again every few seconds until a write works, and the Err that comes back with the Held is
    /// for the caller to show (the game still starts).
    pub fn take(root: &Path, me: &Me) -> (Held, Option<String>) {
        let started_at = now();
        let lock = |beat_at| Lock { device: me.device.clone(), id: me.id.clone(), started_at, beat_at };
        let first = write(root, &lock(started_at)).err();
        let stop = Arc::new(AtomicBool::new(false));
        let (r, s) = (root.to_path_buf(), stop.clone());
        let (device, id) = (me.device.clone(), me.id.clone());
        let failed = first.is_some();
        let thread = std::thread::spawn(move || {
            let (mut waited, mut failed) = (0, failed);
            while !s.load(Ordering::SeqCst) {
                std::thread::sleep(Duration::from_secs(1));
                waited += 1;
                if waited >= if failed { 5 } else { BEAT } {
                    waited = 0;
                    match write(&r, &Lock { device: device.clone(), id: id.clone(), started_at, beat_at: now() }) {
                        Ok(()) => failed = false,
                        Err(e) => {
                            failed = true;
                            eprintln!("saves: could not renew {FILE}: {e}");
                        }
                    }
                }
            }
        });
        (Held { root: root.to_path_buf(), me: me.clone(), stop, thread: Some(thread) }, first)
    }
}

impl Drop for Held {
    fn drop(&mut self) {
        self.stop.store(true, Ordering::SeqCst);
        if let Some(t) = self.thread.take() {
            let _ = t.join();
        }
        release(&self.root, &self.me);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn dir(name: &str) -> PathBuf {
        let d = std::env::temp_dir().join(format!("crest-save-lock-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&d);
        fs::create_dir_all(&d).unwrap();
        d
    }

    fn pc(device: &str, id: &str) -> Me {
        Me { device: device.into(), id: id.into() }
    }

    fn lock(device: &str, id: &str, beat_at: u64) -> Lock {
        Lock { device: device.into(), id: id.into(), started_at: beat_at, beat_at }
    }

    #[test]
    fn no_file_is_free() {
        let d = dir("none");
        assert_eq!(holder(&d, &pc("ALLY", "a"), 1000), None);
        assert!(check(&d, &pc("ALLY", "a")).is_ok());
    }

    #[test]
    fn another_pcs_fresh_lock_holds_and_goes_stale() {
        let d = dir("other");
        write(&d, &lock("DESKTOP", "d", 1000)).unwrap();
        let ally = pc("ALLY", "a");
        assert_eq!(holder(&d, &ally, 1000 + STALE - 1).map(|l| l.device), Some("DESKTOP".into()));
        assert_eq!(holder(&d, &ally, 1000 + STALE), None);
        // a clock a little ahead still counts, one far ahead does not
        assert!(holder(&d, &ally, 1000 - 60).is_some());
        assert_eq!(holder(&d, &ally, 1000 - STALE), None);
    }

    #[test]
    fn own_lock_never_holds() {
        let d = dir("own");
        write(&d, &lock("Ally", "a", 1000)).unwrap();
        assert_eq!(holder(&d, &pc("ALLY", "a"), 1000), None);
        // the same name with another install's id is another PC (two Steam Decks)
        assert!(holder(&d, &pc("Ally", "b"), 1000).is_some());
        // a file without an id: the name decides
        write(&d, &lock("Ally", "", 1000)).unwrap();
        assert_eq!(holder(&d, &pc("ALLY", "b"), 1000), None);
    }

    #[test]
    fn lock_files_and_conflict_copies_are_known() {
        for n in [FILE, ".eshmelweave-in-use.json.tmp", "eshmelweave-in-use (1).json", ".crest-in-use.json.tmp", "crest-in-use (1).json", "crest-in-use-DESKTOP.json", "Crest-In-Use.json"] {
            assert!(is_lock_file(n), "{n}");
        }
        for n in ["account", "account.meta", "crest-in-use.txt", "my-crest-in-use.json"] {
            assert!(!is_lock_file(n), "{n}");
        }
    }

    #[test]
    fn the_install_id_is_made_once_and_kept() {
        let d = dir("id");
        let a = me(Some(&d));
        assert_eq!(a.id.len(), 16);
        assert_eq!(me(Some(&d)), a);
        assert_eq!(me(None).id, "");
    }

    #[test]
    fn unreadable_file_is_free() {
        let d = dir("bad");
        fs::write(d.join(FILE), b"not json").unwrap();
        assert_eq!(holder(&d, &pc("ALLY", "a"), 1000), None);
    }

    #[test]
    fn held_writes_then_removes_only_its_own() {
        let d = dir("held");
        let ally = pc("ALLY", "a");
        {
            let (_h, err) = Held::take(&d, &ally);
            assert_eq!(err, None);
            let l: Lock = serde_json::from_slice(&fs::read(d.join(FILE)).unwrap()).unwrap();
            assert!(same_device(&l, &ally));
        }
        assert!(!d.join(FILE).exists());
        // another PC's file written meanwhile is left alone
        write(&d, &lock("DESKTOP", "d", 1)).unwrap();
        release(&d, &ally);
        assert!(d.join(FILE).exists());
    }
}
