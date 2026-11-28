# 13 Commit Message Convention

One-line, English, imperative: name the concrete class / file / function that changed.

## Format

```
<Verb> <object> [for <reason>]
```

| Part | Rules |
| --- | --- |
| Verb | `Add` / `Update` / `Fix` / `Remove` / `Refactor` / `Rename` |
| Object | `class Cxxx` > `path/file.cpp` > `Xxx::function` > package name > feature |
| Reason | only when it adds real information: `for skip build libmysql.lib` |

## Examples from this repository

```
Update src/text/text_encode.cpp
Update class Ctext_encode
Update coding
Update winIwant/file/file/file.vcxproj
Add MYSQL_LIB_SUPPORT for skip build libmysql.lib
Add class Cfile project
Update int Ctext_line::diff
Add class Ctext_encode
Update text package
```

## Rules

1. **One line only.** No body, no bullet list, no Chinese, no emoji, no trailing period.
2. **English**, keep identifiers exactly as in code (`Cfile`, `Ctext_line::diff`, `file.vcxproj`).
3. Name the **most concrete** changed unit:
   `class Cxxx` > `src/pkg/file.cpp` > `Cxxx::func` > package.
4. Prefer **≤ 72 characters**, hard limit 80.
5. Use `Add` for new class/file/feature, `Update` for behavior/refactor, `Fix` for defects.
6. If a commit spans several units, lead with the dominant one:
   `Add class CfileMeta CfileText CfileDir CfileHash CfilePath, update Cfile`
7. Do not use conventional-commit prefixes (`feat:`, `fix:`) — this repository does not use them.

## Apply to this round

The 2026-11-28 file package work should be written as:

```
Add class CfileMeta CfileText CfileDir CfileHash CfilePath, update Cfile
```

and later smaller commits as:

```
Update src/file/file.cpp
Fix Cfile::compare for missing file
Add doc/file/file-class/13-commit-convention.md
Update doc/file/file-class/12-cli-reference.md
```
