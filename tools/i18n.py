#!/usr/bin/env python3
"""kirsch のメッセージの対訳（compiler/i18n/）を扱う。

    tools/i18n.py check            ソースの日本語のメッセージに、すべて英語の対訳があるか確かめる
    tools/i18n.py missing          対訳のないメッセージを JSON（日本語 → ""）で書き出す
    tools/i18n.py write            compiler/i18n/en.json から messages_en.inc を作り直す
    tools/i18n.py wrap <files...>  日本語の文字列を i18n::tr / i18n::format で包む（移行用）

対訳の元は compiler/i18n/en.json（日本語 → 英語）。messages_en.inc はそこから作る。
ソースのメッセージは、`i18n::tr("...")` と `i18n::format("...", ...)` の最初の文字列
（隣り合う文字列リテラルはつなげる）。
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
I18N = ROOT / "compiler" / "i18n"
CATALOG_JSON = I18N / "en.json"
CATALOG_INC = I18N / "messages_en.inc"
SOURCE_DIRS = [ROOT / "compiler"]
JAPANESE = re.compile(r"[぀-ヿ㐀-鿿！-～　-〿]")
CALLS = ("i18n::tr", "i18n::format")


# ---- C++ の字句（文字列リテラルとコメントを見分けるだけ） ----

def lex_literals(text):
    """文字列リテラルの (開始, 終了, 値) を順に返す。コメントと文字リテラルは飛ばす。"""
    i, n = 0, len(text)
    out = []
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c == "'" and not _digit_separator(text, i):
            # 文字リテラル（U'x' のような接頭辞付きも。数字の区切り 1'000 は除く）
            j = i + 1
            while j < n and text[j] != "'":
                j += 2 if text[j] == "\\" else 1
            i = j + 1
        elif c == '"' or (c == "R" and text.startswith('R"', i) and not _ident_before(text, i)):
            start = i
            if c == "R":
                m = re.match(r'R"([^()\\ ]{0,16})\(', text[i:])
                delim = ")" + m.group(1) + '"'
                body_start = i + m.end()
                end = text.find(delim, body_start)
                value = text[body_start:end]
                i = end + len(delim)
            else:
                # 接頭辞（u8 など）は使っていない
                j = i + 1
                chars = []
                while text[j] != '"':
                    if text[j] == "\\":
                        chars.append(_escape(text[j + 1]))
                        j += 2
                    else:
                        chars.append(text[j])
                        j += 1
                value = "".join(chars)
                i = j + 1
            out.append((start, i, value))
        else:
            i += 1
    return out


def _digit_separator(text, i):
    """text[i] の ' が数値リテラルの区切り（1'000）なら True。"""
    j = i
    while j > 0 and (text[j - 1].isalnum() or text[j - 1] in "_'"):
        j -= 1
    return j < i and text[j].isdigit()


def _ident_before(text, i):
    return i > 0 and (text[i - 1].isalnum() or text[i - 1] == "_")


def _escape(c):
    return {"n": "\n", "t": "\t", "r": "\r", "0": "\0", "\\": "\\", '"': '"', "'": "'"}.get(c, c)


def literal_groups(text):
    """隣り合う（空白と改行だけで分かれた）文字列リテラルをつなげた (開始, 終了, 値) の並び。"""
    groups = []
    for start, end, value in lex_literals(text):
        if groups and text[groups[-1][1]:start].strip() == "":
            s, _, v = groups[-1]
            groups[-1] = (s, end, v + value)
        else:
            groups.append((start, end, value))
    return groups


def cpp_literal(value):
    out = ['"']
    for ch in value:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


# ---- ソースのメッセージ ----

def source_files():
    for d in SOURCE_DIRS:
        for p in sorted(d.rglob("*")):
            if p.suffix in (".cpp", ".hpp") and "i18n" not in p.parts:
                yield p


def messages_in(text):
    """i18n::tr(...) と i18n::format(...) の最初の文字列。"""
    found = []
    for start, _end, value in literal_groups(text):
        before = text[:start].rstrip()
        if before.endswith("("):
            head = before[:-1].rstrip()
            if any(head.endswith(call) for call in CALLS):
                found.append(value)
    return found


def source_messages():
    keys = {}
    for p in source_files():
        for value in messages_in(p.read_text(encoding="utf-8")):
            keys.setdefault(value, str(p.relative_to(ROOT)))
    return keys


def placeholders(fmt):
    """std::format の置き換えフィールドを (引数の番号, 書式指定) の集合で返す。

    {{ と }} は文字。{} と {0} のような番号付きを混ぜていれば None を返す（std::format の誤り）。
    英語では語順に合わせて {1} {0} のように番号で並べ替えてよいので、数ではなく
    「どの引数をどの書式で使うか」が日本語と同じかを比べる。
    """
    fields = re.findall(r"\{([^{}]*)\}", fmt.replace("{{", "").replace("}}", ""))
    result = set()
    auto = 0
    kinds = set()
    for field in fields:
        m = re.fullmatch(r"(\d*)(:.*)?", field)
        if not m:
            continue  # 書式文字列ではないメッセージの中の { ... }
        if m.group(1):
            kinds.add("manual")
            index = int(m.group(1))
        else:
            kinds.add("auto")
            index = auto
            auto += 1
        result.add((index, m.group(2) or ""))
    if len(kinds) > 1:
        return None
    return frozenset(result)


# ---- コマンド ----

def load_catalog():
    if not CATALOG_JSON.exists():
        return {}
    return json.loads(CATALOG_JSON.read_text(encoding="utf-8"))


def cmd_check():
    catalog = load_catalog()
    keys = source_messages()
    ok = True
    for ja, where in sorted(keys.items(), key=lambda kv: kv[1]):
        en = catalog.get(ja)
        if not en:
            print(f"対訳がない: {where}: {ja!r}")
            ok = False
        elif placeholders(ja) != placeholders(en):
            print(f"{{}} の使い方が違う: {where}: {ja!r} → {en!r}")
            ok = False
        elif JAPANESE.search(en):
            print(f"英語に日本語が残っている: {where}: {en!r}")
            ok = False
    for ja in sorted(set(catalog) - set(keys)):
        print(f"使っていない対訳: {ja!r}")
        ok = False
    if generated_inc(catalog) != (CATALOG_INC.read_text(encoding="utf-8") if CATALOG_INC.exists() else ""):
        print("messages_en.inc が en.json と合わない（tools/i18n.py write で作り直す）")
        ok = False
    print(f"メッセージ {len(keys)} 個、対訳 {len(catalog)} 個")
    return 0 if ok else 1


def cmd_missing():
    catalog = load_catalog()
    missing = {ja: "" for ja in source_messages() if ja not in catalog}
    json.dump(missing, sys.stdout, ensure_ascii=False, indent=1)
    print()
    return 0


def generated_inc(catalog):
    # C++ の std::string_view の比較（バイトの順）と同じ順に並べる
    lines = ["// このファイルは tools/i18n.py write が compiler/i18n/en.json から作った。編集しないこと。"]
    for ja in sorted(catalog, key=lambda s: s.encode("utf-8")):
        lines.append(f"Entry{{{cpp_literal(ja)}, {cpp_literal(catalog[ja])}}},")
    return "\n".join(lines) + "\n"


def cmd_write():
    catalog = load_catalog()
    CATALOG_JSON.write_text(json.dumps(dict(sorted(catalog.items())), ensure_ascii=False, indent=1) + "\n",
                            encoding="utf-8")
    CATALOG_INC.write_text(generated_inc(catalog), encoding="utf-8")
    print(f"{CATALOG_INC.relative_to(ROOT)} を書いた（{len(catalog)} 個）")
    return 0


FORMAT_CALL = re.compile(r"std::format\s*\(\s*$")


def cmd_wrap(paths):
    for path in paths:
        p = Path(path)
        text = p.read_text(encoding="utf-8")
        edits = []  # (開始, 終了, 置き換え)
        for start, end, value in literal_groups(text):
            if not JAPANESE.search(value):
                continue
            # 生成するファイルの中身（CMake・kirsch.lock・C++ のコメント）と static_assert は訳さない
            head = value.lstrip("\n ")
            if text[start] == "R" or head.startswith(("#", "//")):
                continue
            if re.search(r"static_assert\([^;]*$", text[:start][-200:]):
                continue
            before = text[:start]
            stripped = before.rstrip()
            if any(stripped.endswith(call + "(") or re.search(re.escape(call) + r"\s*\(\s*$", before)
                   for call in CALLS):
                continue  # 包んである
            m = FORMAT_CALL.search(before)
            if m:
                edits.append((m.start(), m.start() + len("std::format"), "i18n::format"))
            else:
                edits.append((start, start, "i18n::tr("))
                edits.append((end, end, ")"))
        for s, e, rep in sorted(edits, key=lambda x: x[0], reverse=True):
            text = text[:s] + rep + text[e:]
        p.write_text(text, encoding="utf-8")
        print(f"{path}: {len([e for e in edits if e[2] != ')'])} 個")
    return 0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd = argv[1]
    if cmd == "check":
        return cmd_check()
    if cmd == "missing":
        return cmd_missing()
    if cmd == "write":
        return cmd_write()
    if cmd == "wrap":
        return cmd_wrap(argv[2:])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
