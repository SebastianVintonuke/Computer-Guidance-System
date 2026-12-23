# 0009 — Logs from older versions open with a warning

- Status: Accepted
- Date: 2026-11-02

## Context

The spec required decoders to read every earlier version of the format. Since
[`constants.jsonc`](../../shared/constants.jsonc) only holds the current version's values, if a new version changed one,
the decoder would have to keep the earlier ones.

That information is not lost: every log stores its `format_version` and the firmware's commit, and the git history has
that era's constants and decoder. The opposite, rejecting everything old, was not a good fit either, because many version
changes might not affect what one wants to look at.

## Decision

- **A log from an older version opens anyway, with a warning** that names both versions. The decoder tries to read it
  with the current rules, without keeping the old constants.
- **If it cannot be read, the error names both versions.**
- **A log from a newer version is still rejected**, because the decoder cannot know how to interpret it.
- **For an exact reading,** use the decoder from that version's commit.

This replaces the "Changing the format" consequence of [ADR 0008](0008-single-source-for-constants.md) where it talks
about keeping the earlier values. It still holds that `SPEC.md` is updated by hand in the same commit.

## Consequences

- **Gained:** changing the format does not force keeping code for each version, and any log can be opened directly.
- **Lost:** the guarantee that an old log reads correctly. A change in structure makes the CRC reject the records, but a
  change in meaning, such as a unit, passes it and gives wrong values that look valid. That is why the warning must
  always be visible.
- **Pending:** if someday there are old flights that still have to be analyzed often, reading that version can be kept
  in the decoder as a one-off case.
