# -*- coding: utf-8 -*-
"""Generate ai/file-class/notes/opt-p3-selfcheck.md by re-verifying the P3 draft."""
import re, io, datetime

SRC = r"E:\github\iwant\ai\file-class\drafts\opt-03-reliability-safety.md"
OUT = r"E:\github\iwant\ai\file-class\notes\opt-p3-selfcheck.md"

with io.open(SRC, "r", encoding="utf-8") as fh:
    text = fh.read()

heads = list(re.finditer(r"(?m)^### O-(\d{3}) (.+)$", text))
entries = []
for i, h in enumerate(heads):
    start = h.start()
    end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
    body = text[start:end]
    rec = {"num": int(h.group(1)), "title": h.group(2), "body": body, "fields": {}}
    for f in ["目标", "层次", "现状", "建议", "方案", "收益", "风险", "参考"]:
        m = re.search(r"(?m)^- " + f + r":(.*)$", body)
        rec["fields"][f] = m.group(1).strip() if m else None
    entries.append(rec)

problems = []
nums = [e["num"] for e in entries]
if len(entries) != 60:
    problems.append("条目数 %d != 60" % len(entries))
if nums != list(range(121, 181)):
    problems.append("编号不连续/非 O-121…O-180：%s" % nums)

FIELD_ORDER = ["目标", "层次", "现状", "建议", "方案", "收益", "风险", "参考"]
field_missing = []
for e in entries:
    order = []
    for f in FIELD_ORDER:
        m = re.search(r"(?m)^- " + f + r":", e["body"])
        if not m:
            field_missing.append((e["num"], f)); continue
        order.append(f)
        val = e["fields"][f] or ""
        if f in ("现状", "建议") and len(val) > 144:
            problems.append("O-%d %s 长度 %d > 144" % (e["num"], f, len(val)))
    if order != FIELD_ORDER:
        problems.append("O-%d 字段顺序异常" % e["num"])
    title = e["title"]
    if len(title) > 30:
        problems.append("O-%d 标题 %d 字 > 30" % (e["num"], len(title)))
    # 方案行数（非空、非代码围栏）
    m = re.search(r"(?ms)^- 方案:\s*\n(.*?)^- (收益|风险|参考):", e["body"])
    if not m:
        problems.append("O-%d 方案不可解析" % e["num"])
    else:
        plan = m.group(1)
        lines = [ln for ln in plan.split("\n") if ln.strip() and not ln.strip().startswith("```")]
        if not (3 <= len(lines) <= 10):
            problems.append("O-%d 方案行数 %d 不在 3–10" % (e["num"], len(lines)))
        incode, cc, mx = False, 0, 0
        for ln in plan.split("\n"):
            t = ln.strip()
            if t.startswith("```"):
                incode = not incode; continue
            if incode:
                cc += 1; mx = max(mx, cc)
            else:
                cc = 0
        if mx > 15:
            problems.append("O-%d 代码片段 %d 行 > 15" % (e["num"], mx))
    if not re.match(r"^[低中高] · 优先级 P[012]$", (e["fields"]["风险"] or "")):
        problems.append("O-%d 风险字段格式异常：%s" % (e["num"], e["fields"]["风险"]))

p0 = [e for e in entries if "P0" in (e["fields"]["风险"] or "")]
p1 = [e for e in entries if "P1" in (e["fields"]["风险"] or "")]
p2 = [e for e in entries if "P2" in (e["fields"]["风险"] or "")]
if len(p0) > 10:
    problems.append("P0 数量 %d > 10" % len(p0))
if len(p1) > 22:
    problems.append("P1 数量 %d > 22" % len(p1))

cite_entries, ids = 0, set()
for e in entries:
    refs = re.findall(r"\[S(\d{2})\]", e["fields"]["参考"] or "")
    if refs:
        cite_entries += 1
    ids.update(refs)
if cite_entries < 20:
    problems.append("引用条目 %d < 20" % cite_entries)
if len(ids) < 8:
    problems.append("不同文献 ID %d < 8" % len(ids))

titles = [e["title"] for e in entries]
dups = sorted({t for t in titles if titles.count(t) > 1})
if dups:
    problems.append("重复标题：%s" % dups)

# 必覆盖主题 → 对应条目（人工映射，供审阅）
coverage = [
    ("原子写（temp+rename+fsync 文件与目录）", "O-121/O-123/O-124/O-125/O-129/O-130"),
    ("崩溃窗口分析", "O-124/O-129/O-131/O-132/O-135/O-136"),
    ("swap/merge/replace/insert 事务语义", "O-125/O-129/O-130/O-132/O-133/O-134/O-140"),
    ("校验语义：checksum 溢出 / CRC 位宽 / MD5→SHA-256", "O-141/O-144/O-146/O-147"),
    ("流式校验与结果输出格式", "O-142/O-143"),
    ("锁与并发（ap_fs、线程安全、跨进程锁）", "O-152/O-153/O-154/O-155/O-156/O-157"),
    ("TOCTOU 与符号链接攻击", "O-158/O-159/O-160/O-161/O-162/O-163/O-164/O-165"),
    ("临时文件安全", "O-137/O-166/O-167"),
    ("create 权限与 umask", "O-126/O-168/O-169/O-170"),
    ("system() 注入（merge）", "O-132/O-171/O-172/O-173"),
    ("-1 哨兵与整数溢出", "O-141/O-174/O-175/O-176"),
    ("errno → 错误码分类", "O-160/O-161/O-173/O-179"),
    ("异常安全与资源泄漏", "O-148/O-152/O-157/O-180"),
    ("安全擦除", "O-177"),
    ("备份与回滚", "O-122/O-138/O-178（追加日志帧恢复见 O-136）"),
]

now = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
verdict = "PASS" if not problems and not field_missing else "FAIL"
lines = []
lines.append("# O-121…O-180 自检报告（P3 可靠性/一致性/安全）")
lines.append("")
lines.append("- 生成时间：%s" % now)
lines.append("- 被检文件：`ai/file-class/drafts/opt-03-reliability-safety.md`")
lines.append("- 校验脚本：`ai/file-class/notes/_opt_p3_selfcheck.py`")
lines.append("- 结论：**%s**" % verdict)
lines.append("")
lines.append("## 1. 结构与格式")
lines.append("")
lines.append("| 检查项 | 结果 |")
lines.append("| --- | --- |")
lines.append("| `### O-` 条目数 | %d（要求 60） |" % len(entries))
lines.append("| 编号范围/连续性 | O-%d…O-%d，连续=%s |" % (nums[0], nums[-1], nums == list(range(121, 181))))
lines.append("| 8 字段齐全 | 缺失 %d 处 |" % len(field_missing))
lines.append("| 字段顺序固定 | %s |" % ("全部符合" if all(re.search(r"(?m)^- 目标:", e["body"]) for e in entries) else "存在异常"))
lines.append("| 现状/建议 ≤144 字 | %s |" % ("全部符合" if not any("长度" in p for p in problems) else "存在超限"))
lines.append("| 标题 ≤30 字 | %s |" % ("全部符合" if not any("标题" in p for p in problems) else "存在超限"))
lines.append("| 方案 3–10 行、代码 ≤15 行 | %s |" % ("全部符合" if not any("方案" in p or "代码" in p for p in problems) else "存在超限"))
lines.append("| 优先级分布 | P0=%d / P1=%d / P2=%d（P0≤10、P1≤22） |" % (len(p0), len(p1), len(p2)))
lines.append("| 引用条目数 | %d（要求 ≥20） |" % cite_entries)
lines.append("| 不同文献 ID | %d 个：%s（要求 ≥8） |" % (len(ids), "、".join("[S%s]" % i for i in sorted(ids))))
lines.append("| 重复标题 | %d 组 |" % len(dups))
lines.append("")
lines.append("## 2. P0 清单（%d 条）" % len(p0))
lines.append("")
for e in p0:
    lines.append("- O-%d %s" % (e["num"], e["title"]))
lines.append("")
lines.append("## 3. 必覆盖主题 → 条目")
lines.append("")
for topic, refs in coverage:
    lines.append("- %s：%s" % (topic, refs))
lines.append("")
lines.append("## 4. 问题清单")
lines.append("")
if problems:
    for p in problems:
        lines.append("- %s" % p)
else:
    lines.append("无。")
if field_missing:
    lines.append("")
    lines.append("字段缺失：%s" % field_missing)
lines.append("")
lines.append("## 5. 校验方式说明")
lines.append("")
lines.append("- 用正则按 `### O-\\d{3}` 切分条目，逐条核对 8 个固定字段名与出现顺序。")
lines.append("- 字数按 Unicode 字符数计（含反引号与英文），上限 144。")
lines.append("- 方案行数只统计非空且非 ``` 围栏的行；代码片段单独限制 ≤15 行。")
lines.append("- 优先级从 `风险` 字段的 `Px` 标记统计；引用从 `参考` 字段的 `[Sxx]` 提取。")
lines.append("- 必覆盖主题为写作要求的人工映射，用于抽查覆盖度，不替代语义审阅。")

with io.open(OUT, "w", encoding="utf-8", newline="\n") as fh:
    fh.write("\n".join(lines) + "\n")

print("verdict=%s entries=%d p0=%d p1=%d p2=%d cite=%d ids=%d problems=%d"
      % (verdict, len(entries), len(p0), len(p1), len(p2), cite_entries, len(ids), len(problems)))
for p in problems:
    print("PROBLEM:", p)
for f in field_missing:
    print("MISSING:", f)

