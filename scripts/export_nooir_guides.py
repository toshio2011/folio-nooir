#!/usr/bin/env python3
"""Build internal EN/MS PDF and EPUB guides from current Nooir Markdown.

Requires pandoc and weasyprint. Touch evidence must be from artifact
16596755799, extracted at --touch-root. No publication or firmware changes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
TOUCH = {
    "pro-light/library-book-actions.png": "2d77699a0f7dcb19e3614203883c41491a80cd26c7be0c4f097a7a6a87072677",
    "pro-light/recent-book-actions.png": "d71eae2f59056e139432fb9f1500227581205704fc16cde575bacde9f4e42adc",
    "picco-light/library-book-actions.png": "30e6dc947e43ff4a0e466d7ae8d6c7c058508d898251e86692997b17e0ce4e7d",
    "picco-light/recent-book-actions.png": "512bb2af500958753cd8818d168ea4c89fe0a98eeb34283c5fbcdbe9ece79dba",
}
CSS = """
@page { size: A5; margin: 15mm 13mm 16mm;
  @bottom-center { content: counter(page); font-size: 9pt; color: #555; } }
body { font-family: "DejaVu Sans", sans-serif; font-size: 10pt;
  line-height: 1.45; color: #202020; }
h1 { font-size: 19pt; line-height: 1.2; }
h2 { font-size: 15pt; margin-top: 1.2em; break-after: avoid; }
h3 { font-size: 11.5pt; break-after: avoid; }\n/* Keep adjacent screenshot headings with their images. */\nh3 + p:has(> img:only-child) { break-before: avoid; break-inside: avoid; text-align: center; }
a { color: #245e81; overflow-wrap: anywhere; }
table { width: 100%; border-collapse: collapse; font-size: 8.5pt; }
th, td { padding: 4px; border: 1px solid #aaa; vertical-align: top;
  overflow-wrap: anywhere; }
th { background: #eee; }
tr { break-inside: avoid; }
img { max-width: 100%; max-height: 92mm; object-fit: contain; }
figure { break-inside: avoid; margin: 1em 0; text-align: center; }
figcaption { font-size: 8pt; color: #444; }
code, pre { font-size: 8pt; overflow-wrap: anywhere; white-space: pre-wrap; }
"""
LINK = re.compile(r"(!?)\[([^\]]*)\]\(([^)\n]+)\)")

def sha(data):
    return hashlib.sha256(data).hexdigest()

def run(*args):
    subprocess.run([str(a) for a in args], check=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--touch-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    ref = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip()
    guide = ROOT / "docs/user-guide"
    evidence = {}
    for name, digest in TOUCH.items():
        device, filename = name.split("/")
        path = args.touch_root.resolve() / "reader-drawer-matrix" / ("reader-drawer-" + device) / filename
        if sha(path.read_bytes()) != digest:
            raise ValueError("Touch evidence checksum mismatch: " + name)
        evidence[name] = path
    with tempfile.TemporaryDirectory(prefix="nooir-guide-") as td:
        temp = Path(td)
        css = temp / "guide.css"
        css.write_text(CSS, encoding="utf-8")
        epub_css = temp / "reader.css"
        epub_css.write_text("body { line-height: 1.45; } img { max-width: 100%; height: auto; } table { width: 100%; border-collapse: collapse; } th, td { padding: 0.25em; border: 1px solid #888; } pre { white-space: pre-wrap; }", encoding="utf-8")
        for lang in ("en", "ms"):
            original = (guide / (lang + ".md")).read_text(encoding="utf-8")
            if len(re.findall(r"^## \d+\.", original, re.M)) != 13:
                raise ValueError("Expected thirteen source chapters")
            def link(m):
                image, label, target = m.groups()
                if re.match(r"^(https?://|mailto:|#)", target):
                    return m.group(0)
                path = (guide / target).resolve()
                rel = path.relative_to(ROOT).as_posix()
                if not path.is_file():
                    raise ValueError("Missing guide resource: " + rel)
                if image:
                    return f"![{label}]({path.as_posix()})"
                return f"[{label}](https://github.com/toshio2011/folio-nooir/blob/{ref}/{rel})"
            document = LINK.sub(link, original)
            # Pandoc provides the title from metadata; avoid duplicating the source H1.
            document = re.sub(r"^# [^\n]+\n+", "", document, count=1)
            # Pandoc GFM does not treat bare images as implicit figures. Give each
            # verified appendix screenshot a visible, localized heading/caption.
            if lang == "en":
                document += "\n\n## Appendix: Book Actions (development simulator)\n\n"
                document += "Exact source a629e620; simulator artifact 16596755799. Screens are evidence of earlier software behavior, not physical-device acceptance. Touch controls depend on model and firmware.\n\n"
            else:
                document += "\n\n## Lampiran: Tindakan buku (simulator pembangunan)\n\n"
                document += "Sumber a629e620; artifak simulator 16596755799. Paparan ini ialah bukti perisian terdahulu, bukan pengesahan peranti fizikal. Kawalan sentuh bergantung pada model dan firmware.\n\n"
            for name, path in evidence.items():
                model = "X4 Pro" if name.startswith("pro") else "BOOX Picco"
                menu = "Library" if "library" in name else "Recent Books"
                caption = f"{model} — {menu}: Book Actions" if lang == "en" else f"{model} — {menu}: Tindakan buku"
                document += f"### {caption}\n\n![{caption}]({path.as_posix()})\n\n"
            md = temp / (lang + ".md")
            md.write_text(document, encoding="utf-8")
            title = "Folio Nooir 1.6.8 — " + ("User Guide (Draft)" if lang == "en" else "Panduan Pengguna (Draf)")
            stem = output / ("Folio-Nooir-1.6.8-guide-" + lang + "-DRAFT")
            html = temp / (lang + ".html")
            common = ["pandoc", md, "--from=gfm", "--standalone", "--metadata", "title=" + title,
                      "--metadata", "lang=" + lang, "--toc"]
            run(*common, "--css", css, "--to=html5", "--output", html)
            run("weasyprint", html, Path(str(stem) + ".pdf"))
            run(*common, "--css", epub_css, "--to=epub3", "--epub-chapter-level=2", "--output", Path(str(stem) + ".epub"))
            with zipfile.ZipFile(Path(str(stem) + ".epub")) as archive:
                if archive.testzip() is not None or archive.read("mimetype") != b"application/epub+zip":
                    raise ValueError("Invalid EPUB archive")
                if not any(n.endswith("nav.xhtml") for n in archive.namelist()):
                    raise ValueError("Missing EPUB navigation")
    provenance = {"status": "internal-review-only", "guideCommit": ref, "chaptersPerLanguage": 13,
                  "touchSource": "a629e620a4140bb05fff7afcf59e55e48f67929e", "touchArtifact": 16596755799,
                  "touchHashes": TOUCH,
                  "outputs": {p.name: sha(p.read_bytes()) for p in sorted(output.iterdir())}}
    (output / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")

if __name__ == "__main__":
    main()
