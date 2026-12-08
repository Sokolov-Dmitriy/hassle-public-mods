#!/usr/bin/env python3
"""Локальный и CI-чекер репозитория Hassle Public Mods.

Функции:
  --check-repo             Контракт модов (config.json, CMakeLists.txt, пути, UI, UTF-8 BOM
                           скриптов) и стиль C++ SDK (только rh_workshop_sdk.hpp, без потоков).
  --check-sdk-sync         Сверка SHA-256 файлов v1/rh_workshop_sdk.{h,hpp} и deps/deps.json
                           с публичным репозиторием Sokolov-Dmitriy/hassle-workshop-sdk.
  --check-dlls <dir>       Проверка PE32+ заголовков собранных DLL: AMD64, флаг DLL,
                           экспорт WorkshopPluginInit и статическая линковка CRT (/MT).
  --run-clang-tidy <dir>   Запуск clang-tidy по compile_commands.json для всех build.sources
                           с профилем проверок из workshop-ci.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PLUGIN_ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]{1,30}\.[a-z0-9][a-z0-9-]{1,30}$")
SEMVER_RE = re.compile(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$")
SDK_ABI_DEFINE_RE = re.compile(r"^\s*#\s*define\s+WS_SDK_ABI\s+(\d+)u?\b", re.MULTILINE)

ALLOWED_WIN_LIBS = {"bcrypt", "crypt32", "shell32", "ole32", "version"}
ALLOWED_STDS = {"c++17", "c++20"}

FORBIDDEN_CODE_EXTS = {
    ".dll", ".exe", ".asi", ".hmod", ".lib", ".a", ".so", ".dylib",
    ".obj", ".o", ".pdb", ".vbs", ".bat", ".cmd", ".ps1", ".scr", ".com", ".msi",
}
CPP_EXTS = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl"}
UI_EXTS = {".js", ".html", ".htm"}

RE_SDK_C_INCLUDE = re.compile(r'#\s*include\s*[<"](?:[^>"]*[/\\])?rh_workshop_sdk\.h[>"]')
RE_WS_HOST_HAS = re.compile(r"\bWS_HOST_HAS\b")
RE_WS_HOST_V1 = re.compile(r"\bWsHostV1\b")
RE_THREAD_FORBIDDEN = re.compile(r"(?:\bstd\s*::\s*thread\b|\bCreateThread\b|\b_beginthread(?:ex)?\b)")

RE_UI_FORBIDDEN: list[tuple[str, re.Pattern[str]]] = [
    ("COHTML_MUTATION_OBSERVER", re.compile(r"\b(?:WebKit)?MutationObserver\b")),
    ("DYNAMIC_JS_EVAL", re.compile(r"(?:\beval\s*\(|\bnew\s+Function\s*\()")),
    ("REMOTE_JS_FETCH", re.compile(r"\b(?:fetch\s*\(|XMLHttpRequest|WebSocket\b)")),
]

DYN_CRT_RE = re.compile(
    r"^(?:vcruntime140.*|msvcp140.*|ucrtbase(?:d)?\.dll|api-ms-win-crt-.*|mfc140.*|msvcr\d+\.dll)$",
    re.IGNORECASE,
)

CLANG_TIDY_CHECKS = (
    "-*",
    "clang-analyzer-core.DivideZero",
    "clang-analyzer-core.NullDereference",
    "clang-analyzer-core.StackAddressEscape",
    "clang-analyzer-core.UndefinedBinaryOperatorResult",
    "clang-analyzer-core.uninitialized.Assign",
    "clang-analyzer-core.uninitialized.Branch",
    "clang-analyzer-core.uninitialized.UndefReturn",
    "clang-analyzer-cplusplus.NewDelete",
    "clang-analyzer-cplusplus.Move",
    "bugprone-use-after-move",
    "bugprone-dangling-handle",
    "bugprone-suspicious-memset-usage",
    "bugprone-suspicious-stringview-data-usage",
    "bugprone-string-constructor",
    "bugprone-infinite-loop",
    "bugprone-assert-side-effect",
)

CLANG_TIDY_WARNINGS_AS_ERRORS = (
    "clang-analyzer-core.DivideZero",
    "clang-analyzer-core.NullDereference",
    "clang-analyzer-core.StackAddressEscape",
    "clang-analyzer-core.UndefinedBinaryOperatorResult",
    "clang-analyzer-core.uninitialized.*",
    "clang-analyzer-cplusplus.NewDelete",
    "bugprone-use-after-move",
    "bugprone-dangling-handle",
    "bugprone-suspicious-memset-usage",
    "bugprone-infinite-loop",
)


def strip_cpp_comments(text: str) -> str:
    """Удаляет // и /* ... */ комментарии, сохраняя строковые/символьные литералы и номера строк."""
    out: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        # Сырые строковые литералы C++11: R"delim(...)delim" (или u8R/uR/UR/LR)
        if ch == "R" and i + 1 < n and text[i + 1] == '"':
            j = i + 2
            while j < n and text[j] not in "(\\\r\n\t )":
                j += 1
            if j < n and text[j] == "(":
                delim = text[i + 2 : j]
                end_tok = ")" + delim + '"'
                end_pos = text.find(end_tok, j + 1)
                if end_pos != -1:
                    end_pos += len(end_tok)
                    out.append(text[i:end_pos])
                    i = end_pos
                    continue
        if ch == '"' or ch == "'":
            quote = ch
            out.append(ch)
            i += 1
            while i < n:
                c = text[i]
                out.append(c)
                if c == "\\" and i + 1 < n:
                    out.append(text[i + 1])
                    i += 2
                    continue
                i += 1
                if c == quote:
                    break
            continue
        if ch == "/" and i + 1 < n:
            nxt = text[i + 1]
            if nxt == "/":
                i += 2
                while i < n and text[i] != "\n":
                    i += 1
                continue
            if nxt == "*":
                i += 2
                while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                    if text[i] == "\n":
                        out.append("\n")
                    i += 1
                i = min(i + 2, n)
                continue
        out.append(ch)
        i += 1
    return "".join(out)


def strip_ui_comments(text: str, ext: str) -> str:
    """Удаляет комментарии в JS/HTML, сохраняя номера строк."""
    if ext == ".js":
        return strip_cpp_comments(text)
    if ext in {".html", ".htm"}:
        def _keep_newlines(m: re.Match[str]) -> str:
            return "\n" * m.group(0).count("\n")
        return re.sub(r"<!--[\s\S]*?-->", _keep_newlines, text)
    return text


def is_safe_rel_path(val: object) -> tuple[bool, str]:
    if not isinstance(val, str) or not val:
        return False, "путь должен быть непустой строкой"
    if val.startswith(("/", "\\")) or "\\" in val or re.match(r"^[A-Za-z]:", val):
        return False, f"недопустимый путь: {val}"
    if ".." in Path(val).parts:
        return False, f"переход '..' запрещён: {val}"
    return True, ""


def discover_mods(root: Path) -> list[Path]:
    mods_dir = root / "mods"
    if not mods_dir.is_dir():
        return []
    return sorted(p for p in mods_dir.iterdir() if p.is_dir())


def load_manifests(root: Path, errors: list[str]) -> list[tuple[Path, dict]]:
    manifests: list[tuple[Path, dict]] = []
    for mod_dir in discover_mods(root):
        cfg_path = mod_dir / "config.json"
        if not cfg_path.is_file():
            errors.append(f"{mod_dir.relative_to(root)}: отсутствует config.json")
            continue
        try:
            data = json.loads(cfg_path.read_text(encoding="utf-8-sig"))
        except Exception as exc:
            errors.append(f"{cfg_path.relative_to(root)}: ошибка парсинга JSON: {exc}")
            continue
        if not isinstance(data, dict):
            errors.append(f"{cfg_path.relative_to(root)}: корень config.json должен быть объектом")
            continue
        manifests.append((mod_dir, data))
    return manifests


def check_repo(root: Path) -> int:
    errors: list[str] = []

    sdk_h = root / "v1" / "rh_workshop_sdk.h"
    sdk_hpp = root / "v1" / "rh_workshop_sdk.hpp"
    deps_path = root / "deps" / "deps.json"
    cmake_root = root / "CMakeLists.txt"

    for req in (sdk_h, sdk_hpp, deps_path, cmake_root):
        if not req.is_file():
            errors.append(f"Отсутствует обязательный файл: {req.relative_to(root)}")

    sdk_abi = 1
    if sdk_h.is_file():
        m = SDK_ABI_DEFINE_RE.search(sdk_h.read_text(encoding="utf-8"))
        if m:
            sdk_abi = int(m.group(1))
        else:
            errors.append("v1/rh_workshop_sdk.h: не найден #define WS_SDK_ABI")

    allowed_deps: set[str] = set()
    if deps_path.is_file():
        try:
            deps_data = json.loads(deps_path.read_text(encoding="utf-8-sig"))
            libs = deps_data.get("libraries", {})
            if isinstance(libs, dict):
                allowed_deps = set(libs.keys())
            else:
                errors.append("deps/deps.json: поле libraries должно быть объектом")
        except Exception as exc:
            errors.append(f"deps/deps.json: ошибка парсинга JSON: {exc}")

    cmake_text = cmake_root.read_text(encoding="utf-8") if cmake_root.is_file() else ""
    manifests = load_manifests(root, errors)
    if not manifests:
        errors.append("Не найдено ни одного мода в mods/*")

    seen_ids: dict[str, str] = {}
    for mod_dir, data in manifests:
        mod_rel = mod_dir.relative_to(root).as_posix()
        mod_id = data.get("id")
        ver = data.get("version")
        abi = data.get("sdk_abi")

        if not isinstance(mod_id, str) or len(mod_id) > 63 or not PLUGIN_ID_RE.match(mod_id):
            errors.append(f"{mod_rel}/config.json: некорректный id='{mod_id}'")
        elif mod_id in seen_ids:
            errors.append(f"{mod_rel}/config.json: дублирующийся id='{mod_id}' (уже в {seen_ids[mod_id]})")
        else:
            seen_ids[mod_id] = mod_rel

        if not isinstance(ver, str) or not SEMVER_RE.match(ver):
            errors.append(f"{mod_rel}/config.json: некорректная version='{ver}'")
        if abi != sdk_abi:
            errors.append(f"{mod_rel}/config.json: sdk_abi={abi!r}, ожидалось {sdk_abi}")

        for req_field in ("name", "author", "description"):
            val = data.get(req_field)
            if not isinstance(val, str) or not val.strip():
                errors.append(f"{mod_rel}/config.json: пустое или отсутствующее поле '{req_field}'")

        reg_re = re.compile(rf'ws_add_workshop_plugin\s*\(\s*"{re.escape(mod_rel)}"\s+[A-Za-z0-9_]+\s*\)')
        if not reg_re.search(cmake_text):
            errors.append(f"CMakeLists.txt: не найдена регистрация ws_add_workshop_plugin(\"{mod_rel}\" ...)")

        build = data.get("build")
        if not isinstance(build, dict):
            errors.append(f"{mod_rel}/config.json: отсутствует секция build")
            continue

        std = build.get("std", "c++17")
        if std not in ALLOWED_STDS:
            errors.append(f"{mod_rel}/config.json: неподдерживаемый build.std={std!r}")

        sources = build.get("sources")
        if not isinstance(sources, list) or not sources:
            errors.append(f"{mod_rel}/config.json: build.sources должен быть непустым списком")
            sources = []

        for key, expect_dir in (
            ("sources", False),
            ("include_dirs", True),
            ("tests", False),
            ("test_sources", False),
            ("embed", False),
        ):
            items = build.get(key, [])
            if items is None:
                continue
            if not isinstance(items, list):
                errors.append(f"{mod_rel}/config.json: build.{key} должен быть списком")
                continue
            for item in items:
                ok, reason = is_safe_rel_path(item)
                if not ok:
                    errors.append(f"{mod_rel}/config.json: build.{key}: {reason}")
                    continue
                target = mod_dir / item
                if expect_dir:
                    if not target.is_dir():
                        errors.append(f"{mod_rel}/config.json: каталог build.{key} не найден: {item}")
                elif not target.is_file():
                    errors.append(f"{mod_rel}/config.json: файл build.{key} не найден: {item}")

        for dep in build.get("deps", []) or []:
            if dep not in allowed_deps:
                errors.append(f"{mod_rel}/config.json: зависимость '{dep}' отсутствует в deps/deps.json")

        for lib in build.get("win_libs", []) or []:
            if not isinstance(lib, str) or lib.lower() not in ALLOWED_WIN_LIBS:
                errors.append(f"{mod_rel}/config.json: win_lib '{lib}' не входит в allowlist {sorted(ALLOWED_WIN_LIBS)}")

        # Проверка отсутствия бинарников/скриптов и правил исходников в src/, tests/, ui/
        for sub_name in ("src", "tests", "ui"):
            sub_dir = mod_dir / sub_name
            if not sub_dir.is_dir():
                continue
            for file_path in sorted(sub_dir.rglob("*")):
                if not file_path.is_file():
                    continue
                rel = file_path.relative_to(root).as_posix()
                ext = file_path.suffix.lower()
                if ext in FORBIDDEN_CODE_EXTS:
                    errors.append(f"{rel}: запрещённое расширение файла {ext}")
                    continue

                if sub_name in {"src", "tests"} and ext in CPP_EXTS:
                    raw = file_path.read_text(encoding="utf-8", errors="replace")
                    stripped = strip_cpp_comments(raw)

                    for lineno, line in enumerate(stripped.splitlines(), 1):
                        if RE_SDK_C_INCLUDE.search(line):
                            errors.append(
                                f"{rel}:{lineno}: стиль репозитория требует #include \"rh_workshop_sdk.hpp\" вместо C-заголовка rh_workshop_sdk.h"
                            )
                        if sub_name == "src":
                            if RE_WS_HOST_HAS.search(line):
                                errors.append(f"{rel}:{lineno}: WS_HOST_HAS запрещён (используйте методы ws::Host)")
                            if RE_THREAD_FORBIDDEN.search(line):
                                errors.append(f"{rel}:{lineno}: собственные потоки запрещены (используйте task_post / task_timer)")
                            if RE_WS_HOST_V1.search(line):
                                is_main = file_path.relative_to(mod_dir).as_posix() == "src/main.cpp"
                                is_entry = "WorkshopPluginInit" in line and "const WsHostV1*" in line
                                if not (is_main and is_entry):
                                    errors.append(
                                        f"{rel}:{lineno}: WsHostV1 допустим только в WorkshopPluginInit(const WsHostV1*) в src/main.cpp"
                                    )

                if sub_name == "ui" and ext in UI_EXTS:
                    raw = file_path.read_text(encoding="utf-8", errors="replace")
                    stripped = strip_ui_comments(raw, ext)
                    for lineno, line in enumerate(stripped.splitlines(), 1):
                        for rule, pat in RE_UI_FORBIDDEN:
                            if pat.search(line):
                                errors.append(f"{rel}:{lineno}: [{rule}] запрещённый паттерн в UI")

    # Проверка UTF-8 BOM у PowerShell-скриптов (для совместимости с Windows PowerShell 5.1)
    scripts_dir = root / "scripts"
    if scripts_dir.is_dir():
        for ps1 in sorted(scripts_dir.glob("*.ps1")):
            head = ps1.read_bytes()[:3]
            if head != b"\xef\xbb\xbf":
                errors.append(f"{ps1.relative_to(root).as_posix()}: PowerShell-скрипт должен сохраняться в UTF-8 с BOM")

    if errors:
        print("ERRORS:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print(f"[check-repo] OK: проверено модов: {len(manifests)}, проблем не найдено.")
    return 0


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_sdk_sync(root: Path, sdk_repo: str, sdk_ref: str) -> int:
    rel_files = ("v1/rh_workshop_sdk.h", "v1/rh_workshop_sdk.hpp", "deps/deps.json")
    errors: list[str] = []

    for rel in rel_files:
        local_path = root / rel
        if not local_path.is_file():
            errors.append(f"{rel}: отсутствует локальный файл")
            continue
        url = f"https://raw.githubusercontent.com/{sdk_repo}/{sdk_ref}/{rel}"
        req = urllib.request.Request(url, headers={"User-Agent": "hassle-public-mods-ci"})
        try:
            with urllib.request.urlopen(req, timeout=15) as resp:
                remote_bytes = resp.read()
        except (urllib.error.URLError, TimeoutError) as exc:
            errors.append(f"{rel}: не удалось скачать {url}: {exc}")
            continue

        local_sha = sha256_bytes(local_path.read_bytes().replace(b"\r\n", b"\n"))
        remote_sha = sha256_bytes(remote_bytes.replace(b"\r\n", b"\n"))
        if local_sha != remote_sha:
            errors.append(f"{rel}: SHA-256 не совпадает с {sdk_repo}@{sdk_ref} (local={local_sha}, remote={remote_sha})")
        else:
            print(f"[check-sdk-sync] OK {rel}: {local_sha}")

    if errors:
        print("SDK SYNC ERRORS:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1
    return 0


def rva_to_offset(rva: int, sections: list[tuple[int, int, int, int]]) -> int | None:
    for vaddr, vsize, raw_size, raw_ptr in sections:
        span = max(vsize, raw_size)
        if vaddr <= rva < vaddr + span:
            off = rva - vaddr
            if off < raw_size:
                return raw_ptr + off
            return None
    return None


def read_cstr(buf: bytes, off: int | None) -> str:
    if off is None or off < 0 or off >= len(buf):
        return ""
    end = buf.find(b"\x00", off)
    if end == -1:
        end = len(buf)
    return buf[off:end].decode("ascii", errors="replace")


def inspect_pe64_dll(path: Path) -> tuple[list[str], list[str], list[str]]:
    """Возвращает (errors, exports, imported_dlls) для PE32+ DLL."""
    data = path.read_bytes()
    errors: list[str] = []
    if len(data) < 0x40 or data[:2] != b"MZ":
        return ([f"{path.name}: не является PE-файлом (нет MZ)"], [], [])

    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if e_lfanew + 24 > len(data) or data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
        return ([f"{path.name}: некорректный заголовок PE"], [], [])

    machine, num_sections, _ts, _sym, _nsym, opt_size, chars = struct.unpack_from(
        "<HHIIIHH", data, e_lfanew + 4
    )
    if machine != 0x8664:
        errors.append(f"{path.name}: Machine=0x{machine:04X}, ожидался AMD64 (0x8664)")
    if not (chars & 0x2000):
        errors.append(f"{path.name}: отсутствует флаг IMAGE_FILE_DLL (0x2000)")

    opt_off = e_lfanew + 24
    if opt_off + opt_size > len(data) or opt_size < 112:
        return ([f"{path.name}: усечённый OptionalHeader"], [], [])

    magic = struct.unpack_from("<H", data, opt_off)[0]
    if magic != 0x20B:
        errors.append(f"{path.name}: OptionalHeader.Magic=0x{magic:04X}, ожидался PE32+ (0x20B)")
        return (errors, [], [])

    num_rva = struct.unpack_from("<I", data, opt_off + 108)[0]
    dd_off = opt_off + 112

    def data_dir(idx: int) -> tuple[int, int]:
        if idx >= num_rva or dd_off + (idx + 1) * 8 > len(data):
            return (0, 0)
        return struct.unpack_from("<II", data, dd_off + idx * 8)

    sec_off = opt_off + opt_size
    sections: list[tuple[int, int, int, int]] = []
    for i in range(num_sections):
        cur = sec_off + i * 40
        if cur + 40 > len(data):
            break
        vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<IIII", data, cur + 8)
        sections.append((vaddr, vsize, raw_size, raw_ptr))

    exports: list[str] = []
    exp_rva, exp_size = data_dir(0)
    if exp_rva and exp_size:
        exp_off = rva_to_offset(exp_rva, sections)
        if exp_off is not None and exp_off + 40 <= len(data):
            num_names, _addr_funcs, addr_names_rva, _ord_rva = struct.unpack_from(
                "<IIII", data, exp_off + 24
            )
            names_off = rva_to_offset(addr_names_rva, sections)
            if names_off is not None:
                for i in range(num_names):
                    if names_off + (i + 1) * 4 > len(data):
                        break
                    name_rva = struct.unpack_from("<I", data, names_off + i * 4)[0]
                    name = read_cstr(data, rva_to_offset(name_rva, sections))
                    if name:
                        exports.append(name)

    if "WorkshopPluginInit" not in exports:
        errors.append(f"{path.name}: не найден экспорт WorkshopPluginInit (экспорты: {exports})")

    imports: list[str] = []
    imp_rva, imp_size = data_dir(1)
    if imp_rva and imp_size:
        cur_off = rva_to_offset(imp_rva, sections)
        while cur_off is not None and cur_off + 20 <= len(data):
            ilt, ts, fwd, name_rva, iat = struct.unpack_from("<IIIII", data, cur_off)
            if ilt == 0 and ts == 0 and fwd == 0 and name_rva == 0 and iat == 0:
                break
            dll_name = read_cstr(data, rva_to_offset(name_rva, sections))
            if dll_name:
                imports.append(dll_name)
                if DYN_CRT_RE.match(dll_name):
                    errors.append(f"{path.name}: динамическая зависимость от CRT '{dll_name}' (ожидается /MT)")
            cur_off += 20

    delay_rva, delay_size = data_dir(13)
    if delay_rva and delay_size:
        cur_off = rva_to_offset(delay_rva, sections)
        while cur_off is not None and cur_off + 32 <= len(data):
            attrs, name_rva, mod_h, iat, int_rva, biat, uiat, ts = struct.unpack_from("<IIIIIIII", data, cur_off)
            if attrs == 0 and name_rva == 0 and mod_h == 0 and iat == 0 and int_rva == 0 and biat == 0 and uiat == 0 and ts == 0:
                break
            dll_name = read_cstr(data, rva_to_offset(name_rva, sections))
            if dll_name:
                imports.append(dll_name)
                if DYN_CRT_RE.match(dll_name):
                    errors.append(f"{path.name}: delay-load зависимость от CRT '{dll_name}' (ожидается /MT)")
            cur_off += 32

    return (errors, exports, imports)


def check_dlls(root: Path, dll_dir: Path) -> int:
    errors: list[str] = []
    if not dll_dir.is_dir():
        print(f"ERROR: каталог DLL не найден: {dll_dir}", file=sys.stderr)
        return 1

    manifests = load_manifests(root, errors)
    for mod_dir, data in manifests:
        plugin_id = data.get("id")
        if not isinstance(plugin_id, str):
            continue
        dll_path = dll_dir / f"{plugin_id}.dll"
        if not dll_path.is_file():
            errors.append(f"{mod_dir.name}: не найдена DLL {dll_path}")
            continue
        pe_errors, exports, imports = inspect_pe64_dll(dll_path)
        errors.extend(pe_errors)
        if not pe_errors:
            print(f"[check-dlls] OK {dll_path.name}: AMD64 DLL, /MT, exports={exports}, imports={len(imports)}")

    if errors:
        print("DLL CHECK ERRORS:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1
    return 0


def find_clang_tidy() -> str | None:
    found = shutil.which("clang-tidy") or shutil.which("clang-tidy-20")
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin\clang-tidy.exe")
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def run_clang_tidy(root: Path, build_dir: Path) -> int:
    clang_tidy_bin = find_clang_tidy()
    if not clang_tidy_bin:
        print("ERROR: clang-tidy не найден в PATH или C:\\Program Files\\LLVM\\bin", file=sys.stderr)
        return 1

    compile_db = build_dir / "compile_commands.json"
    if not compile_db.is_file():
        print(f"ERROR: не найден {compile_db}", file=sys.stderr)
        return 1

    errors: list[str] = []
    manifests = load_manifests(root, errors)
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1

    cfg_json = json.dumps({
        "Checks": ",".join(CLANG_TIDY_CHECKS),
        "WarningsAsErrors": ",".join(CLANG_TIDY_WARNINGS_AS_ERRORS),
    })

    for mod_dir, data in manifests:
        sources = (data.get("build") or {}).get("sources") or []
        src_paths = [str((mod_dir / s).resolve()) for s in sources if isinstance(s, str) and (mod_dir / s).is_file()]
        if not src_paths:
            continue
        header_filter = rf".*mods[/\\]{re.escape(mod_dir.name)}[/\\]src[/\\].*"
        cmd = [
            clang_tidy_bin,
            "-p", str(build_dir),
            "--quiet",
            f"--header-filter={header_filter}",
            f"--config={cfg_json}",
            *src_paths,
        ]
        print(f"[clang-tidy] {data.get('id', mod_dir.name)} ({len(src_paths)} files)...", flush=True)
        proc = subprocess.run(cmd, check=False)
        if proc.returncode != 0:
            print(f"ERROR: clang-tidy завершился с кодом {proc.returncode} на {mod_dir.name}", file=sys.stderr, flush=True)
            return proc.returncode

    print("[clang-tidy] OK: предупреждений уровня ошибки не найдено.", flush=True)
    return 0


def find_llvm_tool(name: str) -> str | None:
    found = shutil.which(name)
    if found:
        return found
    win_llvm = Path(r"C:\Program Files\LLVM\bin") / f"{name}.exe"
    if win_llvm.is_file():
        return str(win_llvm)
    return None


def coverage_badge_color(pct: float) -> str:
    if pct >= 80.0:
        return "brightgreen"
    if pct >= 70.0:
        return "green"
    if pct >= 60.0:
        return "yellowgreen"
    if pct >= 50.0:
        return "yellow"
    if pct >= 40.0:
        return "orange"
    return "red"


def summarize_llvm_cov(root: Path, export_data: dict, mod_names: list[str]) -> dict:
    """Агрегирует summary покрытия по файлам mods/<mod>/src/* из JSON llvm-cov export."""
    root_prefix = root.resolve().as_posix().rstrip("/").lower() + "/"
    known_mods = {m.lower(): m for m in mod_names}
    dedup: dict[str, tuple[str, int, int, int, int]] = {}

    data_entries = export_data.get("data") or []
    files = (data_entries[0].get("files") if data_entries and isinstance(data_entries[0], dict) else None) or []

    for entry in files:
        raw_name = str(entry.get("filename") or "").replace("\\", "/")
        norm = raw_name.lower()
        if norm.startswith(root_prefix):
            rel = raw_name[len(root_prefix) :]
        else:
            idx = norm.find("/mods/")
            if idx != -1:
                rel = raw_name[idx + 1 :]
            elif norm.startswith("mods/"):
                rel = raw_name
            else:
                continue

        rel_norm = rel.lstrip("/")
        parts = rel_norm.split("/")
        if len(parts) < 4 or parts[0].lower() != "mods" or parts[2].lower() != "src":
            continue
        mod_key = parts[1].lower()
        canonical_mod = known_mods.get(mod_key, parts[1])

        summary = entry.get("summary") or {}
        lines = summary.get("lines") or {}
        funcs = summary.get("functions") or {}
        lc = int(lines.get("covered") or 0)
        lt = int(lines.get("count") or 0)
        fc = int(funcs.get("covered") or 0)
        ft = int(funcs.get("count") or 0)

        key = rel_norm.lower()
        prev = dedup.get(key)
        if prev is None or (lc, lt) > (prev[1], prev[2]):
            dedup[key] = (canonical_mod, lc, lt, fc, ft)

    per_mod: dict[str, dict[str, int | float]] = {
        m: {"lines_covered": 0, "lines_total": 0, "funcs_covered": 0, "funcs_total": 0, "files": 0, "line_pct": 0.0}
        for m in mod_names
    }
    total_lc = 0
    total_lt = 0
    total_fc = 0
    total_ft = 0

    for mod_name, lc, lt, fc, ft in dedup.values():
        bucket = per_mod.setdefault(
            mod_name,
            {"lines_covered": 0, "lines_total": 0, "funcs_covered": 0, "funcs_total": 0, "files": 0, "line_pct": 0.0},
        )
        bucket["lines_covered"] = int(bucket["lines_covered"]) + lc
        bucket["lines_total"] = int(bucket["lines_total"]) + lt
        bucket["funcs_covered"] = int(bucket["funcs_covered"]) + fc
        bucket["funcs_total"] = int(bucket["funcs_total"]) + ft
        bucket["files"] = int(bucket["files"]) + 1
        total_lc += lc
        total_lt += lt
        total_fc += fc
        total_ft += ft

    for bucket in per_mod.values():
        lt = int(bucket["lines_total"])
        lc = int(bucket["lines_covered"])
        bucket["line_pct"] = round((lc * 100.0 / lt), 1) if lt > 0 else 0.0

    total_pct = round((total_lc * 100.0 / total_lt), 1) if total_lt > 0 else 0.0
    return {
        "files_counted": len(dedup),
        "lines_covered": total_lc,
        "lines_total": total_lt,
        "funcs_covered": total_fc,
        "funcs_total": total_ft,
        "line_pct": total_pct,
        "color": coverage_badge_color(total_pct),
        "mods": per_mod,
    }


def render_coverage_markdown(summary: dict) -> str:
    lines = [
        "### Test Coverage (`mods/*/src/`, `llvm-cov`)",
        "",
        "| Mod | Files | Lines | Functions | Line Coverage |",
        "|---|---:|---:|---:|---:|",
    ]
    for mod_name, m in summary["mods"].items():
        lc = int(m["lines_covered"])
        lt = int(m["lines_total"])
        fc = int(m["funcs_covered"])
        ft = int(m["funcs_total"])
        pct = float(m["line_pct"])
        lines.append(f"| `{mod_name}` | {m['files']} | {lc}/{lt} | {fc}/{ft} | **{pct:.1f}%** |")
    lines.append(
        f"| **Total** | **{summary['files_counted']}** | **{summary['lines_covered']}/{summary['lines_total']}** | **{summary['funcs_covered']}/{summary['funcs_total']}** | **{summary['line_pct']:.1f}%** |"
    )
    lines.append("")
    return "\n".join(lines)


def collect_coverage(
    root: Path,
    build_dir: Path,
    json_out: Path | None,
    summary_out: Path | None,
) -> int:
    llvm_profdata = find_llvm_tool("llvm-profdata")
    llvm_cov = find_llvm_tool("llvm-cov")
    if not llvm_profdata or not llvm_cov:
        print("ERROR: llvm-profdata или llvm-cov не найдены в PATH", file=sys.stderr, flush=True)
        return 1

    profraw_dir = build_dir / "profraw"
    profraws = sorted(profraw_dir.glob("*.profraw")) if profraw_dir.is_dir() else []
    if not profraws:
        print(f"ERROR: не найдены *.profraw в {profraw_dir}", file=sys.stderr, flush=True)
        return 1

    test_exes = sorted(build_dir.glob("*_tests.exe"))
    if not test_exes:
        print(f"ERROR: не найдены *_tests.exe в {build_dir}", file=sys.stderr, flush=True)
        return 1

    profdata_path = build_dir / "coverage.profdata"
    merge_cmd = [llvm_profdata, "merge", "-sparse", *[str(p) for p in profraws], "-o", str(profdata_path)]
    merge_proc = subprocess.run(merge_cmd, check=False)
    if merge_proc.returncode != 0:
        print(f"ERROR: llvm-profdata merge завершился с кодом {merge_proc.returncode}", file=sys.stderr, flush=True)
        return merge_proc.returncode

    export_cmd = [llvm_cov, "export", str(test_exes[0])]
    for exe in test_exes[1:]:
        export_cmd.extend(["-object", str(exe)])
    export_cmd.extend([f"-instr-profile={profdata_path}", "--summary-only"])

    export_proc = subprocess.run(export_cmd, capture_output=True, text=True, encoding="utf-8", check=False)
    if export_proc.returncode != 0:
        print(export_proc.stderr, file=sys.stderr, flush=True)
        print(f"ERROR: llvm-cov export завершился с кодом {export_proc.returncode}", file=sys.stderr, flush=True)
        return export_proc.returncode

    export_data = json.loads(export_proc.stdout)
    mod_names = [m.name for m in discover_mods(root)]
    summary = summarize_llvm_cov(root, export_data, mod_names)
    if summary["lines_total"] == 0:
        print("ERROR: llvm-cov не вернул ни одной строки из mods/*/src/", file=sys.stderr, flush=True)
        return 1

    pct_str = f"{summary['line_pct']:.1f}%"
    print(
        f"[coverage] OK: lines={summary['lines_covered']}/{summary['lines_total']} ({pct_str}), "
        f"functions={summary['funcs_covered']}/{summary['funcs_total']}, files={summary['files_counted']}",
        flush=True,
    )

    if json_out is not None:
        json_out.parent.mkdir(parents=True, exist_ok=True)
        endpoint_payload = {
            "schemaVersion": 1,
            "label": "coverage",
            "message": pct_str,
            "color": summary["color"],
        }
        json_out.write_text(json.dumps(endpoint_payload, indent=2) + "\n", encoding="utf-8")

    if summary_out is not None:
        summary_out.parent.mkdir(parents=True, exist_ok=True)
        md = render_coverage_markdown(summary)
        with summary_out.open("a", encoding="utf-8") as fh:
            fh.write(md + "\n")

    return 0


def main() -> int:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")

    parser = argparse.ArgumentParser(description="Проверки качества и CI для hassle-public-mods")
    parser.add_argument("--check-repo", action="store_true", help="Проверить контракты модов, пути и стиль SDK")
    parser.add_argument("--check-sdk-sync", action="store_true", help="Сверить v1/ и deps/deps.json с hassle-workshop-sdk")
    parser.add_argument("--sdk-repo", default="Sokolov-Dmitriy/hassle-workshop-sdk", help="Репозиторий эталонного SDK")
    parser.add_argument("--sdk-ref", default="master", help="Ветка/тег эталонного SDK")
    parser.add_argument("--check-dlls", type=Path, default=None, help="Проверить PE32+ заголовки собранных DLL в каталоге")
    parser.add_argument("--run-clang-tidy", type=Path, default=None, help="Прогнать clang-tidy по compile_commands.json")
    parser.add_argument("--collect-coverage", type=Path, default=None, help="Собрать покрытие тестами (llvm-cov) из build-dir")
    parser.add_argument("--coverage-json", type=Path, default=None, help="Путь для Shields.io endpoint JSON покрытия")
    parser.add_argument("--coverage-summary", type=Path, default=None, help="Путь для дозаписи Markdown-таблицы покрытия")

    args = parser.parse_args()
    if not (
        args.check_repo
        or args.check_sdk_sync
        or args.check_dlls
        or args.run_clang_tidy
        or args.collect_coverage
    ):
        parser.print_help()
        return 2

    rc = 0
    if args.check_repo:
        rc |= check_repo(ROOT)
    if args.check_sdk_sync:
        rc |= check_sdk_sync(ROOT, args.sdk_repo, args.sdk_ref)
    if args.check_dlls is not None:
        rc |= check_dlls(ROOT, args.check_dlls.resolve())
    if args.run_clang_tidy is not None:
        rc |= run_clang_tidy(ROOT, args.run_clang_tidy.resolve())
    if args.collect_coverage is not None:
        rc |= collect_coverage(ROOT, args.collect_coverage.resolve(), args.coverage_json, args.coverage_summary)
    return 1 if rc != 0 else 0


if __name__ == "__main__":
    raise SystemExit(main())
