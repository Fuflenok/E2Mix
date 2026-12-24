#!/usr/bin/env python3
"""Install the newest locally downloaded E2Mix Linux ZIP, with a reusable build cache."""
import argparse
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess as sp
import sys
import tempfile
import zipfile

ARCHIVE = re.compile(r"E2Mix-(\d+\.\d+(?:\.\d+)?)-Linux\.zip$", re.I)
VERSION = re.compile(r"\d+\.\d+(?:\.\d+)?$")
LIMIT = 128 * 1024 * 1024

def version_key(value):
    if not VERSION.fullmatch(value):
        raise ValueError(f"Unsupported version: {value}")
    return tuple(int(n) for n in (value + ".0").split(".")[:3])

def version_full(value):
    return ".".join(map(str, version_key(value)))

def downloads():
    result = []
    try:
        found = sp.run(["xdg-user-dir", "DOWNLOAD"], capture_output=True, text=True, timeout=3, check=True).stdout.strip()
        if found:
            result.append(Path(found).expanduser())
    except (OSError, sp.SubprocessError):
        pass
    return list(dict.fromkeys([*result, Path.home()/"Downloads", Path.cwd()]))

def newest_archive(dirs):
    options = []
    for directory in dirs:
        if directory.is_dir():
            for path in directory.glob("E2Mix-*-Linux.zip"):
                match = ARCHIVE.fullmatch(path.name)
                if match and path.is_file():
                    options.append((version_key(match.group(1)), path.stat().st_mtime, path))
    if not options:
        raise ValueError("Download the new E2Mix-<version>-Linux.zip first (or pass the ZIP path).")
    return max(options, key=lambda x:(x[0],x[1]))[2]

def safe_relative(name):
    parts = name.split("/")
    if not parts or any(not part or part in (".","..") or "\\" in part or ":" in part for part in parts):
        raise ValueError(f"Invalid archive path: {name}")
    if parts[0] in ("build-linux", ".git", ".codex", ".agents"):
        raise ValueError(f"Disallowed archive path: {name}")
    return Path(*parts)

def read_archive(path):
    match = ARCHIVE.fullmatch(path.name)
    if not match:
        raise ValueError("Expected E2Mix-<version>-Linux.zip")
    version = match.group(1)
    root = "E2Mix-" + version
    files = {}
    with zipfile.ZipFile(path) as z:
        entries=z.infolist()
        if len(entries)>1000 or sum(f.file_size for f in entries)>LIMIT:
            raise ValueError("Archive is too large")
        for entry in entries:
            name=entry.filename
            if entry.is_dir() and name==root+"/":
                continue
            if not name.startswith(root+"/"):
                raise ValueError(f"Unexpected archive root: {name}")
            relative=name[len(root)+1:].rstrip("/") if entry.is_dir() else name[len(root)+1:]
            relative=safe_relative(relative).as_posix()
            mode=(entry.external_attr>>16)&0xffff
            if stat.S_ISLNK(mode) or (stat.S_IFMT(mode) not in (0,stat.S_IFREG,stat.S_IFDIR)):
                raise ValueError(f"Non-regular archive member: {name}")
            if entry.is_dir():
                continue
            if relative in files:
                raise ValueError(f"Duplicate file: {relative}")
            files[relative]=z.read(entry)
    required={"CMakeLists.txt","build-linux.sh","install-linux.sh","main.cpp","postinst","mint.py"}
    if not required.issubset(files):
        raise ValueError("Not a complete E2Mix source archive")
    cmake=files["CMakeLists.txt"].decode("utf-8")
    project=re.search(r"project\s*\(\s*E2Mix\s+VERSION\s+(\d+\.\d+\.\d+)\b",cmake,re.I)
    if not project or version_key(project.group(1))!=version_key(version):
        raise ValueError("Archive/CMake version mismatch")
    return version_full(version),files

def checked_path(root,relative):
    item=root/safe_relative(relative)
    for p in (item,*item.parents):
        if p==root.parent:
            break
        if p.is_symlink():
            raise ValueError(f"Symlink in update cache: {p}")
    return item

def sync_sources(cache,files):
    cache.mkdir(parents=True,exist_ok=True)
    root=cache/"source"
    if root.is_symlink():
        raise ValueError("Source cache is a symlink")
    root.mkdir(exist_ok=True)
    manifest=cache/"manifest.json"
    if manifest.is_symlink():
        raise ValueError("Manifest is a symlink")
    old=json.loads(manifest.read_text(encoding="utf-8")) if manifest.exists() else []
    if not isinstance(old,list) or not all(isinstance(x,str) for x in old):
        raise ValueError("Invalid updater cache manifest")
    for relative in set(old)|set(files):
        checked_path(root,relative)
    changed=0
    for relative,data in files.items():
        path=checked_path(root,relative)
        path.parent.mkdir(parents=True,exist_ok=True)
        if not path.is_file() or path.read_bytes()!=data:
            with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as temp:
                temp.write(data)
                temp_path=Path(temp.name)
            try:
                temp_path.chmod(0o644)
                os.replace(temp_path,path)
            finally:
                if temp_path.exists():
                    temp_path.unlink()
            changed+=1
        if relative in ("postinst","build-linux.sh","install-linux.sh","mint.py"):
            path.chmod(0o755)
    for relative in set(old)-set(files):
        path=checked_path(root,relative)
        if path.is_file():
            path.unlink()
            changed+=1
    manifest.write_text(json.dumps(sorted(files)),encoding="utf-8")
    return root,changed

def run(*command,cwd=None,env=None):
    return sp.run(command,check=True,cwd=cwd,env=env)

def is_running():
    return sp.run(["pgrep","-u",str(os.getuid()),"-x","E2Mix"],stdout=sp.DEVNULL).returncode==0

def installed_version():
    result=sp.run(["dpkg-query","-W","-f=${db:Status-Abbrev} ${Version}","e2mix"],capture_output=True,text=True)
    if result.returncode==0 and result.stdout.startswith("ii "):
        return result.stdout.split()[-1]
    return None

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive",nargs="?",type=Path,help="Explicit ZIP path; otherwise use newest ZIP in Downloads/current directory")
    parser.add_argument("--jobs",type=int,default=2,help="Parallel build jobs (default: 2)")
    parser.add_argument("--reinstall",action="store_true",help="Install again if version is identical")
    parser.add_argument("--dry-run",action="store_true",help="Verify ZIP and print selected version without changing anything")
    args=parser.parse_args()
    if not 1<=args.jobs<=64:
        parser.error("--jobs must be 1..64")
    path=args.archive.expanduser().resolve() if args.archive else newest_archive(downloads())
    version,files=read_archive(path)
    print(f"Archive: {path}\nE2Mix version: {version}",flush=True)
    if args.dry_run:
        return 0
    if not sys.platform.startswith("linux") or os.geteuid()==0:
        raise ValueError("Run as your regular user on Linux Mint, not sudo.")
    import fcntl
    cache=Path(os.environ.get("XDG_CACHE_HOME",str(Path.home()/".cache")))/"e2mix-updater"
    cache.mkdir(parents=True,exist_ok=True)
    with (cache/"update.lock").open("a") as lock:
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise ValueError("Another E2Mix update is already running")
        previous=installed_version()
        if previous:
            if sp.run(["dpkg","--compare-versions",version,"lt",previous]).returncode==0:
                raise ValueError(f"Installed version {previous} is newer; refusing to downgrade")
            if sp.run(["dpkg","--compare-versions",version,"eq",previous]).returncode==0 and not args.reinstall:
                print(f"E2Mix {previous} is already installed. Use --reinstall only if needed.")
                return 0
        root,changed=sync_sources(cache,files)
        print(f"Source files updated: {changed}; reusing previous build cache.",flush=True)
        env=dict(os.environ,JOBS=str(args.jobs))
        run("bash","build-linux.sh",cwd=root,env=env)
        arch=sp.check_output(["dpkg","--print-architecture"],text=True).strip()
        package=root/"build-linux"/f"e2mix_{version}_{arch}.deb"
        if not package.is_file():
            raise ValueError(f"Build did not create {package.name}")
        for field,expected in (("Package","e2mix"),("Version",version),("Architecture",arch)):
            if sp.check_output(["dpkg-deb","-f",str(package),field],text=True).strip()!=expected:
                raise ValueError(f"Unexpected package {field}")
        was_running=is_running()
        while is_running():
            input("Build finished. Quit E2Mix via the tray, then press Enter to install: ")
        command=["sudo","apt-get","install","-y","--no-remove"]
        if args.reinstall:
            command.append("--reinstall")
        run(*command,str(package))
        print(f"E2Mix {version} installed. Your workspace and presets were retained.",flush=True)
        if was_running:
            sp.Popen(["/usr/bin/E2Mix"],stdin=sp.DEVNULL,stdout=sp.DEVNULL,stderr=sp.DEVNULL,start_new_session=True)
    return 0

if __name__=="__main__":
    try:raise SystemExit(main())
    except (OSError,ValueError,zipfile.BadZipFile,sp.SubprocessError,EOFError,KeyboardInterrupt) as exc:
        print(f"Update stopped: {exc}",file=sys.stderr)
        raise SystemExit(1)
