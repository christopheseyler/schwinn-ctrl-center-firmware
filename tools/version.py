"""Script PlatformIO (extra_scripts, pré-compilation) : injecte FW_VERSION.

Ordre de priorité :
  1. variable d'environnement FW_VERSION (le workflow de release y met le tag, ex. v0.2.0) ;
  2. `git describe --tags --dirty` (v0.1.0-3-gabc123 devient 0.1.0+3.gabc123 : même version
     pour la comparaison OTA, la release suivante est bien proposée) ;
  3. « 0.0.0-dev ».
"""
import os
import re
import subprocess

Import("env")  # noqa: F821  (fourni par PlatformIO)


def describe():
    try:
        out = subprocess.run(["git", "describe", "--tags", "--dirty", "--match", "v*"],
                             capture_output=True, text=True, timeout=10,
                             cwd=env.subst("$PROJECT_DIR"))  # noqa: F821
    except (OSError, subprocess.SubprocessError):
        return None
    if out.returncode != 0:
        return None
    m = re.match(r"^v?(\d+\.\d+\.\d+(?:-[0-9A-Za-z.]+?)?)(?:-(\d+)-g([0-9a-f]+))?(-dirty)?$",
                 out.stdout.strip())
    if not m:
        return None
    version, ahead, sha, dirty = m.groups()
    meta = []
    if ahead:
        meta += [ahead, "g" + sha]
    if dirty:
        meta.append("dirty")
    return version + ("+" + ".".join(meta) if meta else "")


version = os.environ.get("FW_VERSION", "").strip().lstrip("v") or describe() or "0.0.0-dev"
print("FW_VERSION = %s" % version)
env.Append(CPPDEFINES=[("FW_VERSION", '\\"%s\\"' % version)])  # noqa: F821
