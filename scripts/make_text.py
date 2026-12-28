#!/usr/bin/env python3
"""i18n/*.txt -> builder/text_data.hpp (UTF-16 texts)."""
import pathlib

root = pathlib.Path(__file__).resolve().parent.parent
LANGS = ['en', 'zh', 'hi', 'es', 'fr', 'ar', 'bn', 'pt', 'ru', 'ur', 'id', 'de', 'ja', 'ko', 'tr']
RTL = {'ar', 'ur'}
keys = (root / 'i18n/keys.txt').read_text(encoding='utf-8').split('\n')[:-1]
text = {l: (root / f'i18n/{l}.txt').read_text(encoding='utf-8').split('\n')[:-1] for l in LANGS}
for l in LANGS:
    assert len(text[l]) == len(keys), l


def wide(s):
    return 'L"' + ''.join(c if c.isascii() and c not in '"\\' else ('\\' + c if c in '"\\' else '\\u%04x' % ord(c)) for c in s) + '"'


b = ['// Made by scripts/make_text.py from i18n/*.txt.', '#pragma once', 'enum Text : int { ' + ', '.join('T_' + k for k in keys) + ', T_count };',
     'constexpr int kLangCount = %d;' % len(LANGS), 'const wchar_t *const kLangCodes[] = {%s};' % ', '.join('L"%s"' % l for l in LANGS),
     'const bool kLangRtl[] = {%s};' % ', '.join('true' if l in RTL else 'false' for l in LANGS), 'const wchar_t *const kTexts[%d][T_count] = {' % len(LANGS)]
b += ['{' + ',\n '.join(wide(t) for t in text[l]) + '},' for l in LANGS] + ['};']
(root / 'builder/text_data.hpp').write_text('\n'.join(b) + '\n')
