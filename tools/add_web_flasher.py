#!/usr/bin/env python3
"""Add the FM-1 installer to a staged QC-33 browser release."""

import argparse
import hashlib
import html
import json
from pathlib import Path
import re
import shutil
import sys


def replace_once(page, old, new):
    if page.count(old) != 1:
        raise SystemExit(f"Expected one {old!r} in the page")
    return page.replace(old, new)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("site", type=Path, help="Staged Virtual FM-1 site with index.html")
    parser.add_argument("package", type=Path, help="Built QC-33 .fwsc")
    parser.add_argument("build", help="Build identifier shown to the tester")
    args = parser.parse_args()

    base = Path(__file__).resolve().parents[1] / "base"
    sys.path.insert(0, str(base / "tools"))
    from make_site import fill, product_of, strip_module

    package = args.package.read_bytes()
    if len(package) < 20 * 0x30:
        raise SystemExit("The FM-1 package is truncated")
    product = product_of(package)
    if not re.fullmatch(r"FM-1_8461[0-9]{2}([0-9]{4})?", product) or b"FELUCCA-LOADER-1" not in package:
        raise SystemExit("Expected a QC-33 FM-1 package with its update loader")
    digest = hashlib.sha256(package).hexdigest()
    name = f"qc-33-{digest[:12]}.fwsc"
    package_url = f"../firmware/{name}"

    site = args.site
    index = site / "index.html"
    emulator = replace_once(
        index.read_text(encoding="utf-8"),
        "  <h1>QC-33</h1>",
        '  <h1>QC-33</h1>\n  <p><a href="../install/">Flash a physical FM-1</a></p>',
    )

    web = base / "web"
    installer = fill(
        (web / "installer.html").read_text(encoding="utf-8"),
        {
            "NAME": "QC-33",
            "RES": "QC-33 data",
            "RES_JA": "QC-33 のデータ",
            "REPO": "https://github.com/QuadraCollision/qc33",
            "REPO_SHORT": "github.com/QuadraCollision/qc33",
            "LICENSE": "MPL-2.0",
            "CREDITS": "",
        },
        "QC-33 installer",
    )
    lib = "\n".join(
        strip_module((web / part).read_text(encoding="utf-8"))
        for part in ("fm1ports.js", "fm1pkg.js", "fm1ota.js")
    )
    meta = {
        "version": f"test build {args.build}",
        "product": product,
        "pkg": package_url,
        "sha256": digest,
        "backup": True,
        "res": None,
        "boot": None,
    }
    installer = replace_once(installer, "/*LIB*/", lib)
    installer = replace_once(installer, "/*META*/", json.dumps(meta).replace("<", "\\u003c"))
    installer = replace_once(installer, "/*APP*/", "null")
    installer = replace_once(
        installer,
        'if (productOf(pkg) !== meta.product)',
        'if (await sha256hex(pkg) !== meta.sha256 || productOf(pkg) !== meta.product)',
    )
    installer = replace_once(
        installer,
        '$("go").addEventListener("click", () => run(image, meta.product, false));',
        """let installPending = false;
async function startInstall(...args) {
  if (installPending) return;
  installPending = true;
  try { await run(...args); } finally { installPending = false; }
}
$("go").addEventListener("click", () => startInstall(image, meta.product, false));""",
    )
    installer = replace_once(
        installer, "run(stock.image, stock.product, true, stock.sha256)",
        "startInstall(stock.image, stock.product, true, stock.sha256)",
    )
    installer = installer.replace('href="../backup/"', 'href="../companion/"')
    installer = replace_once(
        installer,
        '  <h1>Install QC-33</h1>',
        '  <h1>Install QC-33</h1>\n'
        f'  <p>Test build {html.escape(args.build)} for the M-VAVE FM-1. '
        f'<a href="{package_url}" download>Download firmware (.fwsc)</a></p>',
    )
    installer = replace_once(
        installer, 'href="../" data-t="manual"', 'href="/qc-33.html" data-t="manual"'
    )

    for directory in ("install", "companion", "firmware"):
        (site / directory).mkdir(exist_ok=True)
    (site / "install/index.html").write_text(installer, encoding="utf-8")
    (site / "firmware" / name).write_bytes(package)
    shutil.copyfile(web / "fm1ports.js", site / "fm1ports.js")
    for part in ("index.html", "companion.js", "zip.js"):
        shutil.copyfile(web / "companion" / part, site / "companion" / part)
    for licence in (base / "LICENSES").glob("*.txt"):
        shutil.copyfile(licence, site / "firmware" / licence.name)
    index.write_text(emulator, encoding="utf-8")


if __name__ == "__main__":
    main()
