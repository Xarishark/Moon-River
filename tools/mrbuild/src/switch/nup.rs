//! [moonriver] The player's own `.nup` package (https://github.com/a55uka/nup, SPEC.md v1): the game's titles with
//! their exefs/ and romfs/ already decrypted, so no keys are read. Files are stored raw or as one zstd frame each.
//! The base game and its update (in one .nup, or the update in a second one) give one exefs/ and one romfs/: the
//! update's exefs replaces the base's, its romfs files shadow the base's (SPEC.md, Appendix A, "Update layering").

use crate::game::{EXEFS, TITLE_BASE_ID, TITLE_MASK, TITLE_UPDATE_ID, UPDATE_LABEL};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, HashMap};
use std::fs::{self, File};
use std::io::{Read, Seek, SeekFrom, Write};
use std::path::{Path, PathBuf};

const SUPERBLOCK: usize = 0x80;
const PACKAGE: usize = 0x40;
const DIR: usize = 0x18;
const FILE: usize = 0x50;
const NONE: u32 = 0xFFFF_FFFF;
const KIND_BASE: u8 = 0;
const KIND_UPDATE: u8 = 1;

/// True if `path` has a `.nup` extension (case-insensitive).
pub fn is_nup_file(path: &Path) -> bool {
    path.extension()
        .and_then(|e| e.to_str())
        .map(|e| e.eq_ignore_ascii_case("nup"))
        .unwrap_or(false)
}

fn u32_at(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}

fn u64_at(b: &[u8], o: usize) -> u64 {
    u64::from_le_bytes(b[o..o + 8].try_into().unwrap())
}

/// one stored file: where its bytes are in which .nup
#[derive(Clone)]
pub struct NupFile {
    pub rel_path: String,
    pub size: u64,
    source: usize,
    extent_offset: u64,
    extent_size: u64,
    sha256: [u8; 32],
    zstd: bool,
}

struct Package {
    title_id: u64,
    version: u32,
    kind: u8,
    exefs: Vec<NupFile>,
    romfs: Vec<NupFile>,
}

/// one parsed .nup: its packages with their exefs/ and romfs/ file lists
fn parse(path: &Path, source: usize) -> Result<Vec<Package>, String> {
    let name = path.display();
    let mut f = File::open(path).map_err(|e| format!("{}: {}", name, e))?;
    let len = f.metadata().map_err(|e| format!("{}: {}", name, e))?.len();
    let mut sb = [0u8; SUPERBLOCK];
    f.read_exact(&mut sb).map_err(|_| format!("{}: too small to be a .nup package", name))?;
    if &sb[0..4] != b"NUP\x01" {
        return Err(format!("{}: not a .nup package (version 1)", name));
    }
    let header_size = u16::from_le_bytes([sb[4], sb[5]]) as u64;
    let (toc_off, toc_size, blob_off, file_size) = (u64_at(&sb, 0x08), u64_at(&sb, 0x10), u64_at(&sb, 0x38), u64_at(&sb, 0x40));
    let (pkg_count, flags) = (u32_at(&sb, 0x48) as usize, u32_at(&sb, 0x4C));
    if header_size < SUPERBLOCK as u64
        || toc_off != header_size
        || blob_off % 16 != 0
        || toc_off.checked_add(toc_size).map_or(true, |e| e > blob_off)
        || file_size != len
        || blob_off > len
        || pkg_count == 0
        || flags != 0
    {
        return Err(format!("{}: the .nup header is damaged, or the file is cut short", name));
    }
    if toc_size > 1 << 31 {
        return Err(format!("{}: the .nup table of contents is too large", name));
    }
    let mut toc = vec![0u8; toc_size as usize];
    f.seek(SeekFrom::Start(toc_off))
        .and_then(|_| f.read_exact(&mut toc))
        .map_err(|e| format!("{}: {}", name, e))?;
    if Sha256::digest(&toc)[..] != sb[0x18..0x38] {
        return Err(format!("{}: the .nup table of contents is damaged (hash mismatch)", name));
    }
    let bad = || format!("{}: the .nup table of contents is damaged", name);
    if toc.len() < 0x30 || &toc[0..4] != b"TOC\x01" || u32_at(&toc, 4) as usize != pkg_count {
        return Err(bad());
    }
    let (dir_count, file_count) = (u64_at(&toc, 0x08) as usize, u64_at(&toc, 0x10) as usize);
    let (pool_off, pool_size) = (u64_at(&toc, 0x18) as usize, u64_at(&toc, 0x20) as usize);
    let dirs_off = 0x30usize.checked_add(pkg_count.checked_mul(PACKAGE).ok_or_else(bad)?).ok_or_else(bad)?;
    let files_off = dirs_off.checked_add(dir_count.checked_mul(DIR).ok_or_else(bad)?).ok_or_else(bad)?;
    let children_off = files_off.checked_add(file_count.checked_mul(FILE).ok_or_else(bad)?).ok_or_else(bad)?;
    if children_off > toc.len() || pool_off.checked_add(pool_size).map_or(true, |e| e > toc.len()) {
        return Err(bad());
    }
    let string = |off: u32, n: u32| -> Result<String, String> {
        let (o, n) = (off as usize, n as usize);
        if o.checked_add(n).map_or(true, |e| e > pool_size) {
            return Err(bad());
        }
        let s = std::str::from_utf8(&toc[pool_off + o..pool_off + o + n]).map_err(|_| bad())?;
        // names are labels, never paths (SPEC.md 6.1)
        if s.is_empty() || s == "." || s == ".." || s.contains(['/', '\\', '\0', ':']) {
            return Err(format!("{}: unsafe file name {:?} in the .nup", name, s));
        }
        Ok(s.to_string())
    };
    let child = |slot: usize| -> Result<usize, String> {
        let o = children_off.checked_add(slot.checked_mul(4).ok_or_else(bad)?).ok_or_else(bad)?;
        if o + 4 > toc.len() {
            return Err(bad());
        }
        Ok(u32_at(&toc, o) as usize)
    };
    // every file below dir `d`, with paths relative to it; `depth` stops a looping tree
    fn walk(
        d: usize,
        prefix: &str,
        depth: usize,
        out: &mut Vec<NupFile>,
        ctx: &(usize, usize, usize, &[u8], u64, u64, usize),
        string: &dyn Fn(u32, u32) -> Result<String, String>,
        child: &dyn Fn(usize) -> Result<usize, String>,
        bad: &dyn Fn() -> String,
    ) -> Result<(), String> {
        let &(dirs_off, dir_count, files_off, toc, blob_off, len, source) = ctx;
        if depth > 64 || d >= dir_count {
            return Err(bad());
        }
        let r = &toc[dirs_off + d * DIR..dirs_off + (d + 1) * DIR];
        let (first, count) = (u32_at(r, 8) as usize, u32_at(r, 12) as usize);
        for slot in first..first.checked_add(count).ok_or_else(bad)? {
            let id = child(slot)?;
            if id < dir_count {
                let dr = &toc[dirs_off + id * DIR..dirs_off + (id + 1) * DIR];
                let n = string(u32_at(dr, 0), u32_at(dr, 4))?;
                walk(id, &format!("{}{}/", prefix, n), depth + 1, out, ctx, string, child, bad)?;
                continue;
            }
            let fi = id - dir_count;
            let fr = files_off.checked_add(fi.checked_mul(FILE).ok_or_else(bad)?).ok_or_else(bad)?;
            if fr + FILE > toc.len() {
                return Err(bad());
            }
            let fr = &toc[fr..fr + FILE];
            let (size, ext_off, ext_size, codec) = (u64_at(fr, 8), u64_at(fr, 0x10), u64_at(fr, 0x18), fr[0x40]);
            if codec > 1 {
                return Err(format!("a file in the .nup uses compression {}, which this setup can't read", codec));
            }
            if ext_size > 0 && (ext_off < blob_off || ext_off.checked_add(ext_size).map_or(true, |e| e > len)) {
                return Err(bad());
            }
            if codec == 0 && ext_size != size {
                return Err(bad());
            }
            out.push(NupFile {
                rel_path: format!("{}{}", prefix, string(u32_at(fr, 0), u32_at(fr, 4))?),
                size,
                source,
                extent_offset: ext_off,
                extent_size: ext_size,
                sha256: fr[0x20..0x40].try_into().unwrap(),
                zstd: codec == 1,
            });
        }
        Ok(())
    }
    let ctx = (dirs_off, dir_count, files_off, &toc[..], blob_off, len, source);
    let mut out = Vec::new();
    for i in 0..pkg_count {
        let p = &toc[0x30 + i * PACKAGE..0x30 + (i + 1) * PACKAGE];
        let (exefs_dir, romfs_dir) = (u32_at(p, 0x0C), u32_at(p, 0x10));
        let kind = p[0x18];
        if kind >= 5 {
            return Err(format!("{}: a package of an unknown kind ({}) in the .nup", name, kind));
        }
        let list = |d: u32| -> Result<Vec<NupFile>, String> {
            let mut v = Vec::new();
            if d != NONE {
                walk(d as usize, "", 0, &mut v, &ctx, &string, &child, &bad)?;
            }
            Ok(v)
        };
        let (exefs, romfs) = (list(exefs_dir)?, list(romfs_dir)?);
        out.push(Package {
            title_id: u64_at(p, 0),
            version: u32_at(p, 0x14),
            kind,
            exefs,
            romfs,
        });
    }
    Ok(out)
}

/// the game's exefs/ and romfs/ from the player's .nup package(s): the base game, and the update when there is one
pub struct NupGame {
    sources: Vec<PathBuf>,
    pub exefs: Vec<NupFile>,
    pub romfs: Vec<NupFile>,
}

/// the NSO build ID of an exefs/main
fn main_build_id(data: &[u8]) -> Option<String> {
    (data.len() >= 0x54 && &data[0..4] == b"NSO0").then(|| crate::util::hex(&data[0x40..0x54]))
}

impl NupGame {
    /// `files`: the game's .nup, and a second .nup with the update when the first holds only the base game
    pub fn open(files: &[PathBuf]) -> Result<Self, String> {
        let mut pkgs = Vec::new();
        for (i, f) in files.iter().enumerate() {
            pkgs.extend(parse(f, i)?);
        }
        let mut found: Vec<u64> = Vec::new();
        let mut bases = Vec::new();
        let mut updates = Vec::new();
        for p in pkgs {
            if (p.title_id & TITLE_MASK) != TITLE_BASE_ID || p.title_id & 0xFFF & !0x800 != 0 {
                if !found.contains(&p.title_id) {
                    found.push(p.title_id);
                }
            } else if p.kind == KIND_BASE {
                bases.push(p);
            } else if p.kind == KIND_UPDATE {
                updates.push(p);
            }
        }
        let mut game = Self {
            sources: files.to_vec(),
            exefs: Vec::new(),
            romfs: Vec::new(),
        };
        if bases.is_empty() && updates.is_empty() {
            let ids: Vec<String> = found.iter().map(|t| format!("{:016X}", t)).collect();
            return Err(format!(
                "the .nup holds no {} ({:016X}){}",
                crate::game::DISPLAY_NAME,
                TITLE_BASE_ID,
                if ids.is_empty() {
                    String::new()
                } else {
                    format!("; found title ID(s): {}", ids.join(", "))
                }
            ));
        }
        let want = EXEFS.first().and_then(|e| e.3);
        let matches = |p: &Package| -> bool {
            let Some(m) = p.exefs.iter().find(|f| f.rel_path == "main") else {
                return false;
            };
            game.read(m).ok().and_then(|d| main_build_id(&d)).as_deref() == want && want.is_some()
        };
        // the update with the supported build, else the newest (verify then names the build it found)
        let upd = updates
            .iter()
            .position(|p| matches(p))
            .or_else(|| (0..updates.len()).max_by_key(|&i| updates[i].version));
        let base = bases.into_iter().next();
        let upd = upd.map(|i| updates.swap_remove(i));
        if upd.is_none() && !base.as_ref().map_or(false, |b| matches(b)) {
            return Err(format!(
                "your .nup holds the base game of {} ({:016X}), but not {} ({:016X}), which Moon River needs. \
                 Make a .nup that holds {} too, or pick the .nup with {} as the update.",
                crate::game::DISPLAY_NAME,
                TITLE_BASE_ID,
                UPDATE_LABEL,
                TITLE_UPDATE_ID,
                UPDATE_LABEL,
                UPDATE_LABEL
            ));
        }
        // the base's romfs, with the update's files over it; the update's exefs, else the base's
        let mut romfs: BTreeMap<String, NupFile> = BTreeMap::new();
        for p in base.iter().chain(upd.iter()) {
            for f in &p.romfs {
                romfs.insert(f.rel_path.clone(), f.clone());
            }
        }
        game.exefs = match (&upd, &base) {
            (Some(u), _) if !u.exefs.is_empty() => u.exefs.clone(),
            (_, Some(b)) => b.exefs.clone(),
            _ => Vec::new(),
        };
        game.romfs = romfs.into_values().collect();
        Ok(game)
    }

    /// a reader of one file's uncompressed bytes
    fn reader(&self, f: &NupFile) -> Result<Box<dyn Read>, String> {
        let path = &self.sources[f.source];
        let mut h = File::open(path).map_err(|e| format!("{}: {}", path.display(), e))?;
        h.seek(SeekFrom::Start(f.extent_offset)).map_err(|e| format!("{}: {}", path.display(), e))?;
        let raw = h.take(f.extent_size);
        if !f.zstd {
            return Ok(Box::new(raw));
        }
        let d = ruzstd::decoding::StreamingDecoder::new(raw).map_err(|e| format!("{}: {}: damaged compressed data ({})", path.display(), f.rel_path, e))?;
        Ok(Box::new(d.take(f.size)))
    }

    /// copy one file's bytes to `out`, checking its size and SHA-256 against the table of contents
    fn copy_to(&self, f: &NupFile, out: &mut dyn Write) -> Result<(), String> {
        let mut r = self.reader(f)?;
        let mut h = Sha256::new();
        let mut buf = vec![0u8; 1024 * 1024];
        let mut n = 0u64;
        loop {
            let k = r.read(&mut buf).map_err(|e| format!("{}: {}", f.rel_path, e))?;
            if k == 0 {
                break;
            }
            h.update(&buf[..k]);
            out.write_all(&buf[..k]).map_err(|e| format!("{}: {}", f.rel_path, e))?;
            n += k as u64;
        }
        if n != f.size || h.finalize()[..] != f.sha256 {
            return Err(format!(
                "{}: damaged in the .nup (size or SHA-256 differs from its table of contents)",
                f.rel_path
            ));
        }
        Ok(())
    }

    /// one file's bytes, checked
    pub fn read(&self, f: &NupFile) -> Result<Vec<u8>, String> {
        let mut v = Vec::with_capacity(f.size as usize);
        self.copy_to(f, &mut v)?;
        Ok(v)
    }

    /// an exefs file's bytes, when it's there
    pub fn read_exefs(&self, name: &str) -> Result<Option<Vec<u8>>, String> {
        self.exefs.iter().find(|f| f.rel_path == name).map(|f| self.read(f)).transpose()
    }

    /// the romfs file at `rel`, when it's there
    pub fn find_romfs(&self, rel: &str) -> Option<&NupFile> {
        self.romfs.iter().find(|f| f.rel_path == rel)
    }

    /// the SHA-256 the table of contents gives a file (the content is checked against it when it's unpacked)
    pub fn sha256_hex(f: &NupFile) -> String {
        crate::util::hex(&f.sha256)
    }

    /// the same RomFS manifest tuple as `setup::romfs_manifest`: ((file count, total bytes, sha256 of sorted lines), path -> size)
    pub fn romfs_manifest(&self) -> ((usize, u64, String), HashMap<String, u64>) {
        let sizes: HashMap<String, u64> = self.romfs.iter().map(|f| (f.rel_path.clone(), f.size)).collect();
        let mut lines: Vec<Vec<u8>> = sizes.iter().map(|(r, s)| format!("{}\t{}\n", r, s).into_bytes()).collect();
        lines.sort();
        let mut h = Sha256::new();
        for l in &lines {
            h.update(l);
        }
        ((sizes.len(), sizes.values().sum(), crate::util::hex(&h.finalize())), sizes)
    }

    /// write `files` below `dst` (a `.tmp` and a rename; a file already there with its size is kept, so a cut run
    /// resumes). `on_progress(done files, files, done bytes, bytes)`. Returns (files, written).
    pub fn extract(&self, files: &[NupFile], dst: &Path, on_progress: &mut dyn FnMut(usize, usize, u64, u64)) -> Result<(usize, usize), String> {
        fs::create_dir_all(dst).map_err(|e| format!("{}: {}", dst.display(), e))?;
        let total: u64 = files.iter().map(|f| f.size).sum();
        let (mut done, mut written) = (0u64, 0usize);
        for (i, f) in files.iter().enumerate() {
            let out = dst.join(&f.rel_path);
            if !fs::metadata(&out).map(|m| m.is_file() && m.len() == f.size).unwrap_or(false) {
                if let Some(p) = out.parent() {
                    fs::create_dir_all(p).map_err(|e| format!("{}: {}", p.display(), e))?;
                }
                let tmp = out.with_file_name(format!("{}.tmp", out.file_name().unwrap().to_string_lossy()));
                {
                    let mut w = std::io::BufWriter::new(File::create(&tmp).map_err(|e| format!("{}: {}", tmp.display(), e))?);
                    self.copy_to(f, &mut w)?;
                    w.flush().map_err(|e| format!("{}: {}", tmp.display(), e))?;
                }
                fs::rename(&tmp, &out).map_err(|e| format!("{}: {}", out.display(), e))?;
                written += 1;
            }
            done += f.size;
            on_progress(i + 1, files.len(), done, total);
        }
        Ok((files.len(), written))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    enum Node {
        Dir(BTreeMap<String, Node>),
        File(Vec<u8>),
    }

    fn tree(files: &[(&str, &[u8])]) -> BTreeMap<String, Node> {
        let mut t = BTreeMap::new();
        for (path, data) in files {
            let mut cur = &mut t;
            let parts: Vec<&str> = path.split('/').collect();
            for d in &parts[..parts.len() - 1] {
                let Node::Dir(next) = cur.entry(d.to_string()).or_insert_with(|| Node::Dir(BTreeMap::new())) else {
                    unreachable!()
                };
                cur = next;
            }
            cur.insert(parts[parts.len() - 1].to_string(), Node::File(data.to_vec()));
        }
        t
    }

    enum Kid {
        D(usize),
        F(usize),
    }

    fn add_dir(name: &str, t: &BTreeMap<String, Node>, dirs: &mut Vec<(String, Vec<Kid>)>, files: &mut Vec<(String, Vec<u8>)>) -> usize {
        let id = dirs.len();
        dirs.push((name.to_string(), Vec::new()));
        let mut kids = Vec::new();
        for (n, node) in t {
            match node {
                Node::Dir(sub) => kids.push(Kid::D(add_dir(n, sub, dirs, files))),
                Node::File(d) => {
                    files.push((n.clone(), d.clone()));
                    kids.push(Kid::F(files.len() - 1));
                }
            }
        }
        dirs[id].1 = kids;
        id
    }

    /// a raw (uncompressed) .nup v1: (title id, kind, version, exefs files, romfs files) per package
    fn build_nup(pkgs: &[(u64, u8, u32, &[(&str, &[u8])], &[(&str, &[u8])])]) -> Vec<u8> {
        let (mut dirs, mut files) = (Vec::new(), Vec::new());
        let mut recs = Vec::new();
        for (tid, kind, ver, exefs, romfs) in pkgs {
            let mut root = BTreeMap::new();
            root.insert("exefs".to_string(), Node::Dir(tree(exefs)));
            root.insert("romfs".to_string(), Node::Dir(tree(romfs)));
            let r = add_dir("", &root, &mut dirs, &mut files);
            // exefs sorts before romfs: the root's first two children
            recs.push((*tid, *kind, *ver, r, r + 1, r + 2 + count_dirs(&root, "exefs")));
        }
        let mut pool = Vec::new();
        let mut name_ref = |n: &str| {
            let o = pool.len() as u32;
            pool.extend_from_slice(n.as_bytes());
            (o, n.len() as u32)
        };
        let dir_names: Vec<(u32, u32)> = dirs.iter().map(|(n, _)| name_ref(n)).collect();
        let file_names: Vec<(u32, u32)> = files.iter().map(|(n, _)| name_ref(n)).collect();
        let nd = dirs.len();
        let mut children: Vec<u32> = Vec::new();
        let mut firsts = Vec::new();
        for (_, kids) in &dirs {
            firsts.push(children.len() as u32);
            children.extend(kids.iter().map(|k| match k {
                Kid::D(i) => *i as u32,
                Kid::F(i) => (nd + i) as u32,
            }));
        }
        let files_off = 0x30 + recs.len() * PACKAGE + nd * DIR;
        let children_off = files_off + files.len() * FILE;
        let pool_off = children_off + children.len() * 4;
        let toc_size = pool_off + pool.len();
        let blob_off = (0x80 + toc_size + 15) & !15;
        let mut blob = Vec::new();
        let mut extents = Vec::new();
        for (_, d) in &files {
            while blob.len() % 16 != 0 {
                blob.push(0);
            }
            extents.push((blob_off + blob.len()) as u64);
            blob.extend_from_slice(d);
        }
        let mut toc = vec![0u8; toc_size];
        toc[0..4].copy_from_slice(b"TOC\x01");
        toc[4..8].copy_from_slice(&(recs.len() as u32).to_le_bytes());
        toc[8..16].copy_from_slice(&(nd as u64).to_le_bytes());
        toc[16..24].copy_from_slice(&(files.len() as u64).to_le_bytes());
        toc[24..32].copy_from_slice(&(pool_off as u64).to_le_bytes());
        toc[32..40].copy_from_slice(&(pool.len() as u64).to_le_bytes());
        for (i, (tid, kind, ver, root, exefs, romfs)) in recs.iter().enumerate() {
            let p = &mut toc[0x30 + i * PACKAGE..0x30 + (i + 1) * PACKAGE];
            p[0..8].copy_from_slice(&tid.to_le_bytes());
            p[8..12].copy_from_slice(&(*root as u32).to_le_bytes());
            p[12..16].copy_from_slice(&(*exefs as u32).to_le_bytes());
            p[16..20].copy_from_slice(&(*romfs as u32).to_le_bytes());
            p[20..24].copy_from_slice(&ver.to_le_bytes());
            p[24] = *kind;
        }
        for (i, (_, kids)) in dirs.iter().enumerate() {
            let d = &mut toc[0x30 + recs.len() * PACKAGE + i * DIR..][..DIR];
            d[0..4].copy_from_slice(&dir_names[i].0.to_le_bytes());
            d[4..8].copy_from_slice(&dir_names[i].1.to_le_bytes());
            d[8..12].copy_from_slice(&firsts[i].to_le_bytes());
            d[12..16].copy_from_slice(&(kids.len() as u32).to_le_bytes());
        }
        for (i, (_, data)) in files.iter().enumerate() {
            let f = &mut toc[files_off + i * FILE..][..FILE];
            f[0..4].copy_from_slice(&file_names[i].0.to_le_bytes());
            f[4..8].copy_from_slice(&file_names[i].1.to_le_bytes());
            f[8..16].copy_from_slice(&(data.len() as u64).to_le_bytes());
            f[16..24].copy_from_slice(&(if data.is_empty() { 0 } else { extents[i] }).to_le_bytes());
            f[24..32].copy_from_slice(&(data.len() as u64).to_le_bytes());
            f[32..64].copy_from_slice(&Sha256::digest(data));
        }
        for (i, c) in children.iter().enumerate() {
            toc[children_off + i * 4..][..4].copy_from_slice(&c.to_le_bytes());
        }
        toc[pool_off..].copy_from_slice(&pool);
        let mut out = vec![0u8; blob_off];
        out[0..4].copy_from_slice(b"NUP\x01");
        out[4..6].copy_from_slice(&0x80u16.to_le_bytes());
        out[6..8].copy_from_slice(&1u16.to_le_bytes());
        out[8..16].copy_from_slice(&0x80u64.to_le_bytes());
        out[16..24].copy_from_slice(&(toc_size as u64).to_le_bytes());
        out[0x18..0x38].copy_from_slice(&Sha256::digest(&toc));
        out[0x38..0x40].copy_from_slice(&(blob_off as u64).to_le_bytes());
        out[0x48..0x4C].copy_from_slice(&(recs.len() as u32).to_le_bytes());
        out[0x80..0x80 + toc_size].copy_from_slice(&toc);
        out.extend_from_slice(&blob);
        let len = out.len() as u64;
        out[0x40..0x48].copy_from_slice(&len.to_le_bytes());
        out
    }

    /// dirs below `root`'s child `name`, itself included (romfs's id follows them in pre-order)
    fn count_dirs(root: &BTreeMap<String, Node>, name: &str) -> usize {
        fn n(t: &BTreeMap<String, Node>) -> usize {
            1 + t.values().map(|x| if let Node::Dir(s) = x { n(s) } else { 0 }).sum::<usize>()
        }
        match root.get(name) {
            Some(Node::Dir(t)) => n(t) - 1,
            _ => 0,
        }
    }

    fn nso(bid: &str, payload: &[u8]) -> Vec<u8> {
        let mut out = vec![0u8; 0x100];
        out[0..4].copy_from_slice(b"NSO0");
        for i in 0..20 {
            out[0x40 + i] = u8::from_str_radix(&bid[i * 2..i * 2 + 2], 16).unwrap();
        }
        out.extend_from_slice(payload);
        out
    }

    #[test]
    fn base_and_update_in_one_or_two_nups() {
        let dir = std::env::temp_dir().join(format!("mrbuild_nup_{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        let old = nso("0000000000000000000000000000000000000000", b"v100");
        let new = nso(EXEFS[0].3.unwrap(), b"v120");
        let base = (
            TITLE_BASE_ID,
            KIND_BASE,
            0u32,
            &[("main", &old[..]), ("main.npdm", &b"META-base"[..])][..],
            &[("a.bin", &b"base-a"[..]), ("sub/b.bin", &b"base-b"[..])][..],
        );
        let upd = (
            TITLE_BASE_ID,
            KIND_UPDATE,
            0x20000u32,
            &[("main", &new[..]), ("main.npdm", &b"META-upd"[..])][..],
            &[("a.bin", &b"upd-a"[..]), ("sub/c.bin", &b""[..])][..],
        );
        let dlc = (TITLE_BASE_ID + 0x1001, 2u8, 0u32, &[][..], &[("a.bin", &b"dlc"[..])][..]);

        let check = |g: &NupGame, out: &Path| {
            assert_eq!(g.read_exefs("main.npdm").unwrap().as_deref(), Some(&b"META-upd"[..]));
            g.extract(&g.romfs, out, &mut |_, _, _, _| {}).unwrap();
            assert_eq!(fs::read(out.join("a.bin")).unwrap(), b"upd-a");
            assert_eq!(fs::read(out.join("sub/b.bin")).unwrap(), b"base-b");
            assert_eq!(fs::read(out.join("sub/c.bin")).unwrap(), b"");
            assert_eq!(g.romfs_manifest().0 .0, 3);
            // a second run keeps what is there
            assert_eq!(g.extract(&g.romfs, out, &mut |_, _, _, _| {}).unwrap(), (3, 0));
        };

        let one = dir.join("game.nup");
        fs::write(&one, build_nup(&[base, upd, dlc])).unwrap();
        check(&NupGame::open(&[one.clone()]).unwrap(), &dir.join("out1"));

        let (b, u) = (dir.join("base.nup"), dir.join("update.nup"));
        fs::write(&b, build_nup(&[base])).unwrap();
        fs::write(&u, build_nup(&[upd])).unwrap();
        check(&NupGame::open(&[b.clone(), u]).unwrap(), &dir.join("out2"));

        // the base game alone, without the update: a plain refusal
        assert!(NupGame::open(&[b]).err().unwrap().contains(UPDATE_LABEL));
        // another game
        let other = dir.join("other.nup");
        fs::write(&other, build_nup(&[(0x0100_0000_0000_1000, KIND_BASE, 0, &[("main", &old[..])][..], &[][..])])).unwrap();
        assert!(NupGame::open(&[other]).err().unwrap().contains("0100000000001000"));
        // a changed table of contents, and a changed file
        let mut bytes = fs::read(&one).unwrap();
        bytes[0x90] ^= 1;
        let bad = dir.join("bad.nup");
        fs::write(&bad, &bytes).unwrap();
        assert!(NupGame::open(&[bad.clone()]).err().unwrap().contains("hash mismatch"));
        let mut bytes = fs::read(&one).unwrap();
        let at = bytes.windows(5).position(|w| w == b"upd-a").unwrap();
        bytes[at] ^= 1;
        fs::write(&bad, &bytes).unwrap();
        let g = NupGame::open(&[bad]).unwrap();
        assert!(g.extract(&g.romfs, &dir.join("out3"), &mut |_, _, _, _| {}).err().unwrap().contains("damaged"));
        fs::remove_dir_all(&dir).unwrap();
    }
}
