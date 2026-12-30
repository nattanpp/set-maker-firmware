#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the browser installers of a release from its package (.fwsc).

  python3 tools/make_web_installer.py --package build/dinghy-3.11.0.fwsc --version 3.11.0 --out build/web-install
  [--base https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator] [--source URL]

Writes two files into --out:
  fm1install-<version>.js        web/fm1install.js with this release's package named in it (address, size, SHA-256): a web page
                                 imports it and calls prepare(); the package is fetched from --base and checked before it is used
  fm1-install-<version>.html     one page with the module and the package inside it: double-click it, Chrome or Edge, nothing else

The package is read with the module's own rules (tools/fm1_install.py has the same ones), so a damaged package stops here.
"""
import argparse
import base64
import hashlib
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fm1_install as I  # noqa: E402

BASE = "https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator"
SOURCE = "https://github.com/nattanpp/set-maker-firmware"
MARK = re.compile(r"/\*PACKAGE\*/\nexport const PACKAGE = null;\n/\*END\*/")
# no dash stands in a text a visitor reads
FORBIDDEN = re.compile(r"[\u2013\u2014]")


def die(msg):
    sys.exit(f"make_web_installer: {msg}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--package", required=True)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--base", default=BASE)
    ap.add_argument("--source", default=SOURCE)
    a = ap.parse_args()
    if not re.fullmatch(r"\d+\.\d+(\.\d+)?", a.version):
        die(f"version {a.version!r} is not like 3.11.0")
    raw = open(a.package, "rb").read()
    product, _ = I.load_package(a.package, False)           # raises on a damaged package, or one without the loader
    name = os.path.basename(a.package)
    if name != f"dinghy-{a.version}.fwsc":
        die(f"the package is {name}, expected dinghy-{a.version}.fwsc")
    digest = hashlib.sha256(raw).hexdigest()
    module = open(os.path.join(ROOT, "web/fm1install.js"), encoding="utf-8").read()
    if len(MARK.findall(module)) != 1:
        die("web/fm1install.js has no PACKAGE block to fill in")

    def block(url):
        info = {"name": name, "version": a.version, "product": product, "bytes": len(raw), "sha256": digest, "url": url}
        return "export const PACKAGE = " + json.dumps(info, indent=2) + ";"

    os.makedirs(a.out, exist_ok=True)
    js = MARK.sub(lambda m: block(f"{a.base}/{name}"), module)
    with open(os.path.join(a.out, f"fm1install-{a.version}.js"), "w", encoding="utf-8") as f:
        f.write(js)

    page = open(os.path.join(ROOT, "web/fm1install.html"), encoding="utf-8").read()
    inline = MARK.sub(lambda m: block(None).replace('"url": null', '"url": ""'), module)
    inline = re.sub(r"^// SPDX.*\n", "", inline)
    fields = {"VERSION": a.version, "NAME": name, "BYTES": f"{len(raw):,}", "SOURCE": a.source, "SHA256": digest,
              "MODULE": inline, "DATA": base64.b64encode(raw).decode()}
    for k, v in fields.items():
        if page.count("{{" + k + "}}") < 1:
            die(f"the page has no {{{{{k}}}}}")
    # (the module and the data go in last, one place each: a "{{" inside them is not a field)
    for k in ("VERSION", "NAME", "BYTES", "SOURCE", "SHA256"):
        page = page.replace("{{" + k + "}}", fields[k])
    page = page.replace("{{MODULE}}", "\0MODULE\0").replace("{{DATA}}", "\0DATA\0")
    page = page.replace("\0MODULE\0", inline).replace("\0DATA\0", fields["DATA"])
    with open(os.path.join(a.out, f"fm1-install-{a.version}.html"), "w", encoding="utf-8") as f:
        f.write(page)

    for fn in (f"fm1install-{a.version}.js", f"fm1-install-{a.version}.html"):
        text = open(os.path.join(a.out, fn), encoding="utf-8").read().replace(fields["DATA"], "")
        hit = FORBIDDEN.search(text)
        if hit:
            line = text.count("\n", 0, hit.start()) + 1
            die(f"{fn} line {line}: {hit.group(0)!r} must not appear")
        if "{{" in text and "}}" in text and re.search(r"\{\{[A-Z0-9]+\}\}", text):
            die(f"{fn}: a field was not filled in")
    print(f"fm1install-{a.version}.js       {os.path.getsize(os.path.join(a.out, f'fm1install-{a.version}.js')):>9,} bytes  (package {name}, {len(raw):,} bytes, {digest[:12]}...)")
    print(f"fm1-install-{a.version}.html     {os.path.getsize(os.path.join(a.out, f'fm1-install-{a.version}.html')):>9,} bytes  (the package inside)")


if __name__ == "__main__":
    main()
