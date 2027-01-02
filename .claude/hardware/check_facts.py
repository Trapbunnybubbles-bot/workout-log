#!/usr/bin/env python3
"""Check that every entry in a facts file is supported by its cited PDF page.

Usage, from the project root: check_facts.py hw/facts/PART.json [...]
Needs pdftotext (poppler-utils). Exits 1 if anything fails.

Confirms that the quote is on the page and contains the entry's numbers. It
cannot confirm that the right row was quoted or that bit positions are right.
"""
import hashlib
import json
import re
import subprocess
import sys
from functools import lru_cache
from pathlib import Path

NUMBER = re.compile(r"(?<![\w.])[+-]?\d+(?:,\d{3})*(?:\.\d+)?")


def clean(text):
    text = re.sub("[\u2010-\u2015\u2212]", "-", text)
    return " ".join(text.split()).lower()


@lru_cache(maxsize=None)
def page_text(pdf, page):
    # Both orders: -layout keeps table rows, plain keeps multi-column prose.
    out = []
    for mode in (["-layout"], []):
        run = subprocess.run(
            ["pdftotext", *mode, "-f", str(page), "-l", str(page), pdf, "-"],
            capture_output=True, text=True, errors="replace")
        if run.returncode:
            raise ValueError(f"cannot read page {page} of {pdf}: {run.stderr.strip()}")
        out.append(clean(run.stdout))
    return out


@lru_cache(maxsize=None)
def digest(pdf):
    return hashlib.sha256(Path(pdf).read_bytes()).hexdigest()


def has_number(value, text):
    found = [float(n.replace(",", "")) for n in NUMBER.findall(text)]
    # "-40 to 125" and "+/-5" are both common, so a -5 limit may match "±5".
    return float(value) in found or (
        ("±" in text or "+/-" in text) and abs(float(value)) in map(abs, found))


def has_code(value, text):
    """Match 0x1F against 0x1F, 1Fh, 1F or the same value in binary/decimal."""
    try:
        want = int(str(value), 0)
    except ValueError:
        return clean(str(value)) in text
    for token in re.findall(r"[0-9a-fx_']+[hb]?", text):
        token = token.replace("_", "").replace("'", "")
        for digits, base in ((token.removeprefix("0x").removesuffix("h"), 16),
                             (token.removeprefix("0b").removesuffix("b"), 2), (token, 10)):
            try:
                if int(digits, base) == want:
                    return True
            except ValueError:
                pass
    return False


def check_entry(entry, source, kind):
    """Return (errors, is_visual)."""
    page, quotes = entry.get("page"), entry.get("quote")
    if type(page) is not int or page < 1:
        return ["no valid page"], False
    quotes = [quotes] if isinstance(quotes, str) else quotes
    if not quotes or not all(isinstance(q, str) and q.strip() for q in quotes):
        return ["no quote"], False
    source = entry.get("source", source)
    pdf = source.get("file")
    if not pdf or not Path(pdf).is_file():
        return [f"source PDF not found: {pdf}"], False
    errors = []
    if source.get("sha256") != digest(pdf):
        errors.append("source sha256 does not match the PDF")
    try:
        pages = page_text(pdf, page)
    except ValueError as exc:
        return errors + [str(exc)], False
    if entry.get("visual") is True:
        return errors, True
    quotes = [clean(q) for q in quotes]
    for quote in quotes:
        if not any(quote in text for text in pages):
            errors.append(f"quote not on PDF page {page}: {quote!r}")
    joined = " | ".join(quotes)
    for key in ("min", "typ", "max"):
        value = entry.get(key)
        if value is None:
            continue
        if type(value) not in (int, float):
            errors.append(f"{key} must be a number or null")
        elif not has_number(value, joined):
            errors.append(f"{key}={value} is not in the quote")
    if kind == "pins":
        for key in ("number", "name"):
            value = clean(str(entry.get(key, "")))
            if not value or not re.search(rf"(?<!\w){re.escape(value)}(?!\w)", joined):
                errors.append(f"pin {key} {value!r} is not in the quote")
    if kind in ("registers", "fields"):
        for key in ("address", "reset"):
            if entry.get(key) is not None and not has_code(entry[key], joined):
                errors.append(f"{key}={entry[key]} is not in the quote")
    return errors, False


def entries(data):
    for kind in ("facts", "pins", "registers"):
        for i, entry in enumerate(data.get(kind, [])):
            name = entry.get("id") or entry.get("name") or i
            yield kind, f"{kind}/{name}", entry
            for field in entry.get("fields", []) if kind == "registers" else []:
                yield "fields", f"{kind}/{name}.{field.get('name')}", field


def main(paths):
    if not paths:
        sys.exit(__doc__)
    failed = False
    for path in paths:
        total = bad = visual = 0
        data = json.loads(Path(path).read_text(encoding="utf-8"))
        for kind, label, entry in entries(data):
            total += 1
            errors, is_visual = check_entry(entry, data.get("source", {}), kind)
            bad += bool(errors)
            for error in errors:
                print(f"FAIL   {path} {label}: {error}")
            if is_visual and not errors:
                visual += 1
                print(f"VISUAL {path} {label}: confirm by eye on PDF page {entry['page']}")
        if not total:
            print(f"FAIL   {path}: no entries")
        failed |= bool(bad or not total)
        print(f"{path}: {total - bad - visual} confirmed, {visual} visual, {bad} failed")
    return int(failed)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
