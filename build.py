#!/usr/bin/env python3
"""Build the packs of this repository with open-field's tools, and hold them to the finished files.

  python3 -I build.py [--open-field ../open-field] [--out out] [--only tympan] [--make | --update]

Run it from anywhere. BUILDING.md says what it needs. It reads no firmware file. The layout follows build.py of
https://github.com/LaP0573/open-field-packs, and parts of it are from there: MIT License, Copyright (c) 2026
open-field contributors, the same terms as LICENSE.

What it does:

  1. makes a work folder, <out>/work, with open-field's tools, linker scripts, profile and headers as they were at
     the commit open-field.json names (never the checkout's working files), the toolchain, and each pack's folder at
     the path its recipe.json names its sources by;
  2. runs a pack's own check_presets.py where it has one, then builds each pack there (open-field's
     tools/pack_build.py build3, which also holds the generated card and directory of pictures to the recipe);
  3. holds each result to built.json and to the finished .pack at the top of this repository.

Answers 0 when every pack is the kept one, 1 when one differs, 2 when it could not build. It writes only under --out,
which must be new or empty, and with these two options:

  --make    writes each pack's generated *_card.s and *_pictures.s again from its recipe.json, in place.
  --update  for a change that is meant to change a pack: writes the new .pack at the top and its size and SHA-256 in
            built.json. Refuses a changed pack whose version in recipe.json did not grow.

Standard library only.
"""

import argparse
import hashlib
import importlib.util
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.abspath(__file__))
KEPT = os.path.join(ROOT, "built.json")
NAMED = os.path.join(ROOT, "open-field.json")


class Problem(Exception):
    pass


def read(path):
    with open(path, "rb") as f:
        return f.read()


def read_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def write(path, data):
    with open(path, "wb") as f:
        f.write(data)


def put_open_field(checkout, named, work):
    commit = named["commit"]
    if not os.path.isdir(checkout):
        raise Problem("%s is not there: clone open-field, or name your checkout with --open-field" % checkout)
    if subprocess.run(["git", "-C", checkout, "cat-file", "-e", commit + "^{commit}"], capture_output=True).returncode:
        raise Problem("%s has no commit %s: run git fetch origin %s there" % (checkout, commit, commit))
    paths = ["tools", "linker", named["profile"]] + named["headers"]
    done = subprocess.run(["git", "-C", checkout, "-c", "core.autocrlf=false", "archive", "--format=tar", commit, "--"] + paths,
                          capture_output=True)
    if done.returncode:
        raise Problem("git archive of open-field: %s" % done.stderr.decode("utf-8", "replace").strip())
    with tarfile.open(fileobj=io.BytesIO(done.stdout)) as archive:
        archive.extractall(work, **({"filter": "data"} if hasattr(tarfile, "data_filter") else {}))


def put_toolchain(source, work):
    for part in ("tooling", os.path.join("local", "toolchain")):
        if not os.path.isdir(os.path.join(source, part)):
            raise Problem("%s is not there: BUILDING.md says how to get the toolchain" % os.path.join(source, part))
        shutil.copytree(os.path.join(source, part), os.path.join(work, "open-xy", part),
                        ignore=shutil.ignore_patterns("__pycache__"))


def place_of(folder):
    """The folder a pack's recipe names its sources in, such as tympan/source or examples/sirena."""
    places = {os.path.dirname(path) for path in read_json(os.path.join(ROOT, folder, "recipe.json"))["sources"]}
    if len(places) != 1:
        raise Problem("%s/recipe.json names sources in more than one folder" % folder)
    return places.pop()


def run(work, words, log):
    log.write("\n$ python3 -I %s\n" % " ".join(words))
    log.flush()
    done = subprocess.run([sys.executable, "-I", "-B"] + words, cwd=work, stdout=log, stderr=subprocess.STDOUT)
    if done.returncode:
        raise Problem("%s answered %d: %s says why" % (" ".join(words[:4]), done.returncode, log.name))


def make(packs, places, work, log):
    changed = []
    for pack, folder in packs.items():
        recipe = places[pack] + "/recipe.json"
        for command in ("pictures", "card"):
            for source in read_json(os.path.join(work, recipe))["sources"]:
                if source.endswith("_%s.s" % command):
                    os.remove(os.path.join(work, source))               # in the work folder; the tool writes over nothing
                    run(work, ["tools/pack_build.py", command, "--recipe", recipe, "--out", source], log)
                    data, here = read(os.path.join(work, source)), os.path.join(folder, os.path.basename(source))
                    if read(os.path.join(ROOT, here)) != data:
                        write(os.path.join(ROOT, here), data)
                        changed.append(here)
    return changed


def version_reader(work):
    spec = importlib.util.spec_from_file_location("of_pack_build", os.path.join(work, "tools", "pack_build.py"))
    tool = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(tool)
    return lambda data: tool.parse(data)[0]["version"]


def hold(built, work, update):
    record, version, wrong, renewed = read_json(KEPT), version_reader(work), 0, {}
    for name, data in sorted(built.items()):
        facts = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
        top = os.path.join(ROOT, name)
        before = read(top) if os.path.isfile(top) else None
        if record["files"].get(name) == facts and before == data:
            word = "the same"
        elif update:
            if before is not None and before != data and version(data) <= version(before):
                raise Problem("%s changed and its version is still %d: raise it in recipe.json, then run --make" % (name, version(data)))
            renewed[name] = (facts, data)
            word = "updated"
        else:
            wrong += 1
            word = "DIFFERS"
        print("%-8s  %-20s %7d bytes  sha256 %s  md5 %s" % (word, name, len(data), facts["sha256"], hashlib.md5(data).hexdigest()))
    for name, (facts, data) in renewed.items():
        record["files"][name] = facts
        write(os.path.join(ROOT, name), data)
    if renewed:
        write(KEPT, (json.dumps(record, indent=1) + "\n").encode("utf-8"))
    return 1 if wrong else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--open-field", default=os.environ.get("OPEN_FIELD") or os.path.join(os.path.dirname(ROOT), "open-field"),
                    help="a checkout of open-field (default: $OPEN_FIELD, or open-field beside this repository)")
    ap.add_argument("--open-xy", help="the toolchain's folder (default: open-xy in that checkout)")
    ap.add_argument("--out", default=os.path.join(ROOT, "out"), help="the folder to build in, new or empty (default: out)")
    ap.add_argument("--only", action="append", metavar="PACK", help="build this pack alone (may be given more than once)")
    how = ap.add_mutually_exclusive_group()
    how.add_argument("--make", action="store_true", help="write the cards and directories of pictures anew from the recipes")
    how.add_argument("--update", action="store_true", help="keep what was built: the .pack files at the top and built.json")
    args = ap.parse_args(argv)
    out = os.path.abspath(args.out)
    if os.path.isdir(out) and os.listdir(out):
        print("error: %s is not empty: remove it or name another with --out" % out)
        return 2
    try:
        named = read_json(NAMED)
        packs = named["packs"]
        if args.only:
            wanted = [name if name.endswith(".pack") else name + ".pack" for name in args.only]
            unknown = [name for name in wanted if name not in packs]
            if unknown:
                raise Problem("open-field.json names no %s; it has %s" % (", ".join(unknown), ", ".join(packs)))
            packs = {name: packs[name] for name in wanted}
        work = os.path.join(out, "work")
        os.makedirs(os.path.join(work, "build"))
        put_open_field(os.path.abspath(args.open_field), named, work)
        put_toolchain(os.path.abspath(args.open_xy or os.path.join(args.open_field, "open-xy")), work)
        places = {pack: place_of(folder) for pack, folder in packs.items()}
        for pack, folder in packs.items():
            shutil.copytree(os.path.join(ROOT, folder), os.path.join(work, places[pack]), ignore=shutil.ignore_patterns("build", "__pycache__"))
        with open(os.path.join(out, "build.log"), "w", encoding="utf-8") as log:
            if args.make:
                print("written anew: %s" % (", ".join(make(packs, places, work, log)) or "nothing, each was as its recipe gives it"))
                return 0
            for pack in packs:
                if os.path.isfile(os.path.join(work, places[pack], "check_presets.py")):
                    run(work, [places[pack] + "/check_presets.py"], log)
                run(work, ["tools/pack_build.py", "build3", "--recipe", places[pack] + "/recipe.json",
                           "--profile", named["profile"], "--out", os.path.join(out, pack)], log)
        return hold({pack: read(os.path.join(out, pack)) for pack in packs}, work, args.update)
    except (Problem, OSError, KeyError, ValueError) as problem:
        print("error: %s" % problem)
        return 2


if __name__ == "__main__":
    sys.exit(main())
