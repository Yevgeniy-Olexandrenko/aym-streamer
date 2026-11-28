---
name: write-docs
description: Write or update the documentation of this repository (README.md, protocol and API descriptions, hardware and firmware docs, build and usage guides) in the user's house style. Use this skill whenever the user asks to write, rewrite, extend, restructure, polish or review documentation or a README, describe a protocol, a format, an interface, hardware or a build process for other developers or users ("напиши документацию", "опиши протокол", "обнови README", "сделай описание для разработчиков", "приведи доку в порядок"), even when the skill is not named.
---

# Write documentation

The user reviews the documentation on GitHub, also in the GitHub mobile app. The documentation
is for other developers and users: they must understand and use the project from it alone,
without the sources. Talk to the user in their language (usually Russian), write the
documentation in English.

## 1. Collect the facts first

- Take every fact from the code, the schematics, the datasheets, the related repositories and
  the conversation. Read the code that implements a statement before you write it: timeouts,
  sizes, thresholds, command names, option names, file paths.
- **Never invent.** No concepts that the code and the discussion do not have (for example
  "protocol levels", "versions", "modes" that nobody named), no guessed menu names, no guessed
  behavior. If a fact is not known, leave it out or ask the user. In the reply, list the
  statements that are inferred and not checked, so the user can check them.
- Do not use speculation as a reason ("a simple device can do X"). State the rule and the real
  reason, or only the rule.
- Do not link outdated builds, files or tools. Ask the user when it is not clear whether a file
  is current.

## 2. Structure

- One main document: the root `README.md` of the repository. Move older partial documents into
  it and delete them, unless the user wants them apart.
- Title: `# Name vX.Y` (the project name and the version of the hardware or the product).
- Under the title: a photo or a picture if the repository has one, then a short description of
  what the project is, without a heading: what it does, the main parts, the main programs.
- Then **Contents**: a nested list of links to the sections.
- Main sections are `##` headings, subsections are `###`. GitHub draws a rule under `#` and `##`
  only, so the rules appear only under the main sections. Never write `---` or `***` rules.
- A typical order for a device project: **Hardware**, **Protocol**, **Firmware**, **Software**.
  Use the order that suits the project, but keep each topic in one section.
- Do not repeat a fact in two places. If a fact has a detailed description in one section, do
  not put a short and vaguer copy of it into an overview table.

## 3. Content rules

**Generic specifications** (a protocol, a file format, an interface that other implementations
can use):

- Describe it in general terms, for any implementation. Do not tie it to the project's own
  device or program. Name the project's implementations once, as the reference
  implementations that the specification develops with.
- Keep the numbers and features of one implementation (buffer sizes, thresholds, speeds of one
  device, its commands) in the section of that implementation.
- Mark what is **required**, **recommended** and **optional**, best in a table for each side
  (for example the device and the host). Say what a minimal implementation is and what a good
  implementation is.
- Give a minimal compatible implementation, with short pseudocode for each side.
- For each limit, say why it exists and who enforces it (the protocol, the device, the host).
  Put an important limit into an `[!IMPORTANT]` alert.
- Describe each side's duties: what one side sends, what the other side does with it. A table
  "the reply has → the host does" works well.

**Implementation sections** (hardware, firmware, software):

- Hardware: a short table of the main parts, then the blocks of the circuit, then the files
  (schematic, BOM, Gerbers, drivers) as links. No excess detail.
- Firmware: a features table, the commands, then build and flash steps that a new user can
  follow. Put the long command line build into a `<details>` block.
- Software: one subsection per program, with a command example or a settings table, and a link
  to the program in the repository if it is there.

## 4. Style

- **Simplified Technical English at about 75 %.** Short and clear sentences, one meaning per
  word, active voice, present tense, the same word for the same thing. But not dry: use
  connectors ("thus", "that is", "so"), give the reason where it helps, a sentence can be up to
  about 30 words.
- **No "we", "our", "us"**, no "our streamer", "our host". Use the names: "AYM Streamer",
  "the firmware", "the host", "a streamer".
- **No semicolons inside sentences.** Make two sentences, or use a comma. Use a semicolon only
  when there is no other way.
- List items are full sentences with a capital letter and a period, or short fragments without a
  final punctuation. Do not end list items with semicolons.
- No horizontal rules (see Structure).
- **No diagrams**: no Mermaid, no ASCII art with box drawing characters. They look bad and the
  GitHub mobile app does not show Mermaid. Use numbered steps, tables and examples instead.
- **No empty table cells**, also in the header row. Give each column a name (`Part |
  Description`, `Item | Basic | Advanced`).
- Use the GitHub features where they help the reader:
  - tables for parameters, options, commands, formats, comparisons;
  - alerts `> [!NOTE]`, `> [!TIP]`, `> [!IMPORTANT]`, `> [!WARNING]`, `> [!CAUTION]` for the
    few things a reader must not miss (not more than one per subsection);
  - `<details><summary><b>…</b></summary>` for secondary material (a file format, a long
    command, terminal settings);
  - fenced code blocks with a language (`c`, `cpp`, `bash`, `powershell`) for code and
    commands, a plain block for byte dumps and text output;
  - bytes in hex without `0x` in prose tables (`FF`, `1A`), ranges as `00`-`0F`.
- Relative links for files of the repository (`hardware/v1.2/Schematic.pdf`), anchors for
  sections. Keep the lines at about 100 characters.

## 5. Check

Run the check script on each changed document:

```bash
python .claude/skills/write-docs/scripts/check_doc.py README.md
```

It reports broken anchors and file links, headings of level 1-2 (so you see the rules), `---`
rules, Mermaid blocks, box drawing characters, empty table cells, semicolons in prose, and
"we/our/us". Fix each finding, or tell the user why it stays.

Also:
- Compare the facts with the code once more: each number, name and path.
- Update the project's `CLAUDE.md`: where the documentation is, its sections, and the rule to
  update it with each change of the protocol, the firmware or the hardware.
- Do not commit. In the reply, list what changed, what was checked, and what the user must check
  (inferred facts, how the page looks on GitHub).
