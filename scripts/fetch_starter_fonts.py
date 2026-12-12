#!/usr/bin/env python3
"""Fetch or verify review-only starter CPFONT assets; never install or publish."""
import argparse
import hashlib
import json
import re
import sys
import tempfile
from pathlib import Path
from urllib.parse import urlsplit
from urllib.request import HTTPRedirectHandler, build_opener, Request

HOSTS = {'github.com', 'release-assets.githubusercontent.com', 'objects.githubusercontent.com'}


def allowed(url):
    u = urlsplit(url)
    return u.scheme == 'https' and u.hostname in HOSTS and not u.username and not u.password and u.port in (None, 443)


class SafeRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not allowed(newurl):
            raise ValueError('unapproved redirect host')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def verify(path, asset):
    if path.is_symlink() or not path.is_file() or path.stat().st_size != asset['bytes']:
        raise ValueError('missing, nonregular, or wrong-size file')
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(65536), b''):
            h.update(block)
    if h.hexdigest() != asset['sha256']:
        raise ValueError('SHA-256 mismatch')


def fetch(path, asset):
    if not allowed(asset['url']):
        raise ValueError('unapproved source URL')
    opener = build_opener(SafeRedirect())
    tmp = None
    try:
        with opener.open(Request(asset['url'], headers={'User-Agent': 'Nooir-review-intake/1'}), timeout=30) as response:
            with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
                tmp = Path(f.name)
                total = 0
                while block := response.read(65536):
                    total += len(block)
                    if total > asset['bytes']:
                        raise ValueError('download exceeds declared size')
                    f.write(block)
        verify(tmp, asset)
        # Link rather than replace: never overwrite an existing staged file.
        path.hardlink_to(tmp)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('plan', type=Path)
    parser.add_argument('staging', type=Path)
    parser.add_argument('--fetch', action='store_true', help='download absent candidates; default verifies local staging only')
    args = parser.parse_args()
    plan = json.loads(args.plan.read_text(encoding='utf-8'))
    if plan.get('schema') != 'nooir-starter-bitmap-intake-plan-v1' or plan.get('productionPublicationEnabled') is not False or plan.get('directInstallationEnabled') is not False:
        parser.error('expected disabled review-only intake plan')
    candidates = [s for s in plan['slots'] if s['status'] == 'upstream-candidate-not-downloaded']
    args.staging.mkdir(parents=True, exist_ok=True)
    failures = 0
    for slot in candidates:
        asset = slot['preferred']
        name = slot['name']
        try:
            if not re.fullmatch(r'[A-Za-z0-9]+_(8|10|12|14|16|18|20|22)\.cpfont', name) or name != f"{slot['family']}_{slot['pointSize']}.cpfont":
                raise ValueError('invalid candidate filename')
            if type(asset['bytes']) is not int or not 0 < asset['bytes'] <= 128 * 1024 * 1024 or not re.fullmatch(r'[a-f0-9]{64}', asset['sha256']):
                raise ValueError('invalid size or digest')
            target = args.staging / name
            if args.fetch and not target.exists() and not target.is_symlink():
                fetch(target, asset)
            verify(target, asset)
            print(f'BYTE-VERIFIED {name}')
        except (OSError, ValueError, KeyError) as exc:
            failures += 1
            print(f'REVIEW-BLOCKED {name}: {exc}', file=sys.stderr)
    print(f'{len(candidates)-failures}/{len(candidates)} byte-verified; license, CPFONT structure and device acceptance still required.')
    return int(bool(failures))


if __name__ == '__main__':
    sys.exit(main())
