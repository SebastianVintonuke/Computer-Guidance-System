#!/usr/bin/env python3
"""Generates the firmware's and the tools' constants from shared/constants.jsonc.

Usage: generate_constants.py [--check]
With --check it writes nothing, and fails if the tools' copy is stale. The firmware's copy is not
versioned, and every build regenerates it.
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "shared" / "constants.jsonc"
CPP_OUTPUT = ROOT / "firmware" / "lib" / "core" / "generated_constants.h"
TS_OUTPUT = ROOT / "tools" / "src" / "generated_constants.ts"

# A reader of these takes them from the log's header, so the tools must not be able to use them.
FIRMWARE_ONLY_SECTIONS = {"flight", "rates", "firing"}

NOTICE = "Generated from shared/constants.jsonc. Do not edit: run python3 shared/generate_constants.py"
STRING = r'"(?:\\.|[^"\\])*"'


def parse_jsonc(text):
    """Reads JSON with comments and trailing commas, leaving the strings untouched."""
    without_comments = re.sub(
        rf"({STRING})|//[^\n]*|/\*.*?\*/", lambda match: match.group(1) or "", text, flags=re.DOTALL
    )
    without_commas = re.sub(
        rf"({STRING})|,(\s*[}}\]])", lambda match: match.group(1) or match.group(2), without_comments
    )
    return json.loads(without_commas)


def cpp_name(name):
    return "k" + "".join(part.capitalize() for part in name.split("_"))


def cpp_literal(value, cpp_type):
    return f"{float(value)}f" if cpp_type == "float" else str(value)


def cpp_definition(name, entry):
    cpp_type, value = entry["type"], entry["value"]
    if cpp_type == "string":
        return f"constexpr char {cpp_name(name)}[] = {json.dumps(value)};"
    if cpp_type.endswith("[]"):
        element_type = cpp_type[:-2]
        elements = ", ".join(cpp_literal(element, element_type) for element in value)
        return f"constexpr {element_type} {cpp_name(name)}[] = {{{elements}}};"
    return f"constexpr {cpp_type} {cpp_name(name)} = {cpp_literal(value, cpp_type)};"


def generate_cpp(constants):
    lines = ["#pragma once", "", f"// {NOTICE}", "", "#include <stddef.h>", "#include <stdint.h>", ""]
    lines += ["namespace constants {", ""]
    for section, entries in constants.items():
        lines += [f"namespace {section} {{", ""]
        lines += [cpp_definition(name, entry) for name, entry in entries.items()]
        lines += ["", f"}}  // namespace {section}", ""]
    lines += ["}  // namespace constants", ""]
    return "\n".join(lines)


def generate_ts(constants):
    values = {
        section: {name: entry["value"] for name, entry in entries.items()}
        for section, entries in constants.items()
        if section not in FIRMWARE_ONLY_SECTIONS
    }
    body = json.dumps(values, indent="\t")
    return f"// {NOTICE}\n\nexport const CONSTANTS = {body} as const;\n"


def write_if_changed(path, text):
    # Rewriting an unchanged header would recompile everything that includes it.
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def generate():
    constants = parse_jsonc(SOURCE.read_text())
    write_if_changed(CPP_OUTPUT, generate_cpp(constants))
    write_if_changed(TS_OUTPUT, generate_ts(constants))


def check():
    """Returns whether the tools' copy matches the source."""
    expected = generate_ts(parse_jsonc(SOURCE.read_text()))
    return TS_OUTPUT.exists() and TS_OUTPUT.read_text() == expected


if __name__ == "__main__":
    if "--check" not in sys.argv[1:]:
        generate()
    elif not check():
        sys.exit(f"{TS_OUTPUT.relative_to(ROOT)} is stale: run python3 shared/generate_constants.py")
