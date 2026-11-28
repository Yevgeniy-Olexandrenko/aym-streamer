"""Check a Markdown document against the house style of the write-docs skill.

Usage: python check_doc.py README.md [more.md ...]
Prints one line per finding and exits with 1 if there are findings.
"""
import os
import re
import sys


def slug(text):
    # GitHub anchors: lower case, drop punctuation except '-' and '_', spaces to '-'
    text = re.sub(r'`', '', text.strip().lower())
    text = re.sub(r'[^\w\- ]', '', text)
    return text.replace(' ', '-')


def prose_lines(lines):
    # lines outside fenced code blocks, with their numbers
    fence = False
    for number, line in enumerate(lines, 1):
        if line.lstrip().startswith('```'):
            fence = not fence
            yield number, line, True
            continue
        yield number, line, fence


def check(path):
    findings = []
    base = os.path.dirname(os.path.abspath(path))
    text = open(path, encoding='utf-8').read()
    lines = text.split('\n')

    anchors = {}
    for number, line, code in prose_lines(lines):
        if code:
            if line.strip().startswith('```mermaid'):
                findings.append((number, 'Mermaid diagram: use steps or tables'))
            continue
        heading = re.match(r'^(#{1,6}) (.+)$', line)
        if heading:
            anchor = slug(heading.group(2))
            count = anchors.get(anchor, 0)
            anchors[anchor] = count + 1
            if count:
                anchors[anchor + '-' + str(count)] = 1
            if len(heading.group(1)) <= 2:
                findings.append((number, 'info: level %d heading (GitHub draws a rule): %s'
                                 % (len(heading.group(1)), heading.group(2))))

    for number, line, code in prose_lines(lines):
        if code:
            if re.search(r'[─-╿]', line):
                findings.append((number, 'box drawing characters in a code block'))
            continue
        if re.match(r'^\s*(-{3,}|\*{3,}|_{3,})\s*$', line):
            findings.append((number, 'horizontal rule'))
        if re.search(r'[─-╿]', line):
            findings.append((number, 'box drawing characters'))
        if line.lstrip().startswith('|'):
            cells = [c.strip() for c in line.strip().strip('|').split('|')]
            if not all(re.fullmatch(r':?-+:?', c) for c in cells) and any(c == '' for c in cells):
                findings.append((number, 'empty table cell'))
        prose = re.sub(r'`[^`]*`', '', line)
        prose = re.sub(r'&\w+;', '', prose)
        if ';' in prose:
            findings.append((number, 'semicolon in prose: ' + line.strip()[:80]))
        if re.search(r'\b(we|our|ours|us)\b', prose, re.I):
            findings.append((number, '"we/our/us": ' + line.strip()[:80]))
        for target in re.findall(r'\]\(([^)\s]+)\)', prose):
            if target.startswith(('http://', 'https://', 'mailto:')):
                continue
            if target.startswith('#'):
                if target[1:] not in anchors:
                    findings.append((number, 'broken anchor: ' + target))
                continue
            file_part = target.split('#')[0]
            full = os.path.join(base, file_part.lstrip('/'))
            if not os.path.exists(full):
                findings.append((number, 'missing file: ' + target))
    return findings


def main():
    total = 0
    for path in sys.argv[1:]:
        for number, message in check(path):
            if not message.startswith('info:'):
                total += 1
            print('%s:%d: %s' % (path, number, message))
    sys.exit(1 if total else 0)


if __name__ == '__main__':
    main()
