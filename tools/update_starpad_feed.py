"""Refresh the curated StarPad feed from the publisher's latest stable release."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import tempfile
import urllib.request
import zipfile

REPO = "Unbound-Project/StarPad-Releases"
FEED = "https://raw.githubusercontent.com/tonytrawl/bo2-unbound/main/workshop-starpad-release.txt"
APP = "wiiu/apps/AchievementCentreGX2.wuhb"
PLUGIN = "wiiu/environments/aroma/plugins/AchievementPlugin.wps"

def request(url):
    headers = {"User-Agent": "Unbound-HQ-StarPad-feed", "Accept": "application/vnd.github+json"}
    # Never forward a GitHub API credential to asset/CDN hosts.
    if url.startswith("https://api.github.com/") and os.environ.get("GH_TOKEN"):
        headers["Authorization"] = "Bearer " + os.environ["GH_TOKEN"]
    return urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=120)

def allowed(path):
    if len(path)>400 or any(ord(c)<32 or c in "\\:|<>\"?*" for c in path):
        return False
    if any(p in ("", ".", "..") or p.endswith((".", " ")) or ".unbound-" in p.lower() for p in path.split("/")):
        return False
    if path in (APP, PLUGIN, "wiiu/achievements/sync/origin.txt", "wiiu/achievements/lists/achievements.json"):
        return True
    for prefix, suffixes in (("wiiu/achievements/lists/", (".txt",)),
        ("wiiu/achievements/popup/", (".tex", ".fnt")),
        ("wiiu/achievements/popup/icons/", (".tex", ".pak")),
        ("wiiu/achievements/popup/sounds/", (".pcm",))):
        if path.startswith(prefix) and "/" not in path[len(prefix):] and path.endswith(suffixes):
            return True
    return False

def version(tag):
    if not re.fullmatch(r"v?\d+\.\d+\.\d+", tag):
        raise ValueError("Expected a stable numeric StarPad tag")
    return tuple(map(int, tag.lstrip("v").split(".")))

def generate(root, release, archive):
    tag = release["tag_name"]
    version(tag)
    if release["draft"] or release["prerelease"]:
        raise ValueError("Only stable public releases are published")
    assets = [a for a in release["assets"] if a["name"] == f"StarPad-{tag}.zip"]
    if len(assets)!=1:
        raise ValueError("Expected exactly one publisher StarPad ZIP")
    asset = assets[0]
    expected_url = f"https://github.com/{REPO}/releases/download/{tag}/{asset['name']}"
    if asset["browser_download_url"] != expected_url:
        raise ValueError("Unexpected publisher asset URL")
    size = archive.stat().st_size
    if size != asset["size"] or not 0<size<=128*1024**2:
        raise ValueError("Archive size does not match publisher metadata or HQ limits")
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream,"sha256").hexdigest()
    if asset.get("digest") != "sha256:"+digest:
        raise ValueError("Publisher asset SHA-256 mismatch or missing digest")
    files=[]; seen=set();expanded=0;directories=[]
    with zipfile.ZipFile(archive) as z:
        for entry in z.infolist():
            if entry.is_dir():
                directories.append(entry.filename.rstrip("/"))
                continue
            path=entry.filename
            if not allowed(path) or path.lower() in seen or stat.S_ISLNK(entry.external_attr>>16):
                raise ValueError("Unsafe or duplicate publisher path: "+path)
            if entry.flag_bits&1 or entry.compress_type not in (0,8) or not 0<entry.file_size<=256*1024**2:
                raise ValueError("Unsupported publisher ZIP entry: "+path)
            seen.add(path.lower()); expanded+=entry.file_size
            if len(seen)>4096 or expanded>256*1024**2:
                raise ValueError("Package exceeds HQ's memory/storage safety limits")
            with z.open(entry) as stream:
                filehash=hashlib.file_digest(stream,"sha256").hexdigest()
            files.append((path,filehash,entry.file_size))
    if APP.lower() not in seen or PLUGIN.lower() not in seen:
        raise ValueError("Publisher package must include the app and plugin")
    parents={path[:i] for path,_,_ in files for i,c in enumerate(path) if c=="/"}
    if any(directory not in parents for directory in directories):
        raise ValueError("Publisher ZIP contains an unrelated directory")
    files.sort()
    feed=root/"workshop-starpad-release.txt"
    rows=feed.read_text(encoding="utf-8-sig").splitlines()
    old=next(line.split("|") for line in rows if line.startswith("STARPAD|"))
    if version(tag)<version(old[2]):
        raise ValueError("Publisher latest release would roll back the installed version")
    payload=[f"FILE|{path}|{sha}|{count}" for path,sha,count in files]
    unchanged=(old[2:]==[tag,expected_url,digest,str(size)] and
        [line for line in rows if line.startswith("FILE|")]==payload)
    if unchanged:
        return False
    if version(tag)==version(old[2]):
        raise ValueError("Publisher changed an existing release; manual review required")
    revision=int(old[1])+1
    text="# UNBOUND_PLUGIN_RELEASE_V1\n"+f"STARPAD|{revision}|{tag}|{expected_url}|{digest}|{size}\n"+"\n".join(payload)+"\n"
    catalog=root/"content/catalogs/starpad-catalog.txt"
    fields=catalog.read_text(encoding="utf-8-sig").strip().split("|")
    if len(fields)!=8 or fields[:2]!=["APP","STARPAD"] or fields[5]!=FEED:
        raise ValueError("Unexpected curated StarPad listing")
    fields[7]=",".join(path for path,_,_ in files)
    # All validation completes before any manifest is replaced.
    for target,value in ((feed,text),(root/"content/catalogs/starpad-release.txt",text),
                         (catalog,"|".join(fields)+"\n")):
        target.write_bytes(value.encode("utf-8"))
    print(f"StarPad {tag}: {len(files)} verified files, {size} ZIP bytes, revision {revision}")
    return True

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release-json",type=Path)
    parser.add_argument("--archive",type=Path)
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[1]
    if args.release_json:
        release=json.loads(args.release_json.read_text())
    else:
        with request(f"https://api.github.com/repos/{REPO}/releases/latest") as response:
            release=json.load(response)
    if args.archive:
        generate(root,release,args.archive)
    else:
        # Keep downloads out of the checkout and remove them even after failures.
        with tempfile.TemporaryDirectory(prefix="starpad-feed-") as temporary:
            version(release["tag_name"])
            asset=next(a for a in release["assets"] if a["name"]==f"StarPad-{release['tag_name']}.zip")
            expected=f"https://github.com/{REPO}/releases/download/{release['tag_name']}/{asset['name']}"
            if asset["browser_download_url"]!=expected:
                raise ValueError("Unexpected publisher asset URL")
            archive=Path(temporary)/"StarPad.zip"
            with request(expected) as source,archive.open("wb") as dest:
                count=0
                while data:=source.read(1024*1024):
                    count+=len(data)
                    if count>128*1024**2:
                        raise ValueError("Publisher archive exceeds HQ safety limit")
                    dest.write(data)
            generate(root,release,archive)

if __name__=="__main__":
    main()
