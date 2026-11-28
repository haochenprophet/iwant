# 文献核实记录（06 文件系统/文件操作）

核实日期：2026-11-28。工具：`web_search`（结果中的 URL 与元数据均属实证）、`web_fetch`（HTTP 200 直接打开页面）。
判定：**fetch** = 本次直接抓取页面/索引确认；**search** = 搜索结果直接给出该 URL/元数据（题名、DOI、页码、venue）；**索引** = 通过已抓取的 man7 section 2 目录页 / Open Group 函数目录页确认该手册页存在。
所有写入 `drafts/06-filesystem-literature.md` 的链接均至少属于上述三类之一；未核实的一律未写入或标 `[待核]`。

## 1. 逐条记录

| ID | 方式 | 核实到的内容 | 备注 |
| --- | --- | --- | --- |
| S01 | fetch + search | rename() 规范页 HTTP 200；§2.9.7 锚点（`V2_chap02.html#tag_15_09_07`）由 LKML 引用该 HTML 原文确认；man7 read(2) BUGS 节直接引用 "POSIX.1-2008/SUSv4 Section XSI 2.9.7" | 2018 版即 9699919799；stat/unlink 页在 Open Group functions 目录中出现 |
| S02 | fetch | read(2) 页面 HTTP 200，含短读/EINTR/2.9.7 原文；man7 section 2 目录页（HTTP 200）包含 fsync.2、open.2、write.2、rename.2、mmap.2、copy_file_range.2、stat.2 链接 | 逐 token 用脚本校验目录文件，全部 True |
| S03 | search | 同路径本地化页面存在：CreateFileW（zh-hk）、ReadFile（ja-jp）、FlushFileBuffers（en-ie）、MoveFileExW（lt-lt）、GetFileAttributesExW（fr-fr）；文中语义（MAX_PATH/32767、`\\?\`、MOVEFILE_REPLACE_EXISTING）来自这些页面摘要 | en-us URL 用同路径规范形式，未逐一抓取 en-us |
| S04 | search | ACM DL 页面给出 DOI 10.1145/361011.361061、CACM 17(7)、1974 | |
| S05 | search | DBLP：TOCS 1984，pp.181–197，DOI 10.1145/989.990 | 修正了常见误记的 DOI |
| S06 | search | DOI 10.1145/146941.146943，TOCS 1992 | 页码未核实，未写 |
| S07 | search | USENIX 1995 会议页 URL + 摘要 | |
| S08 | search | IIT Delhi 课程存档 PDF 直接给出论文正文（"LinuxExpo '98 Journaling the ext2fs Filesystem"），页 1–8 由专利局引用信息 corroborate | 官方原始 PDF 未溯源 |
| S09 | search | kernel.org OLS 2007 Vol.2 PDF，pp.21–34 | |
| S10 | search | USENIX OSDI'14 页面；DBLP 元数据 pp.433–448 | |
| S11 | search | USENIX OSDI'06 页面（含作者与 booktitle）；DBLP pp.1–14 | TOCS 2008 扩展版未核实，未引用 |
| S12 | search | ACM DL 页面 DOI 10.1145/2815400.2815402 | |
| S13 | search | FAST'26 论文参考文献给出 "Jens Axboe. Efficient IO with io_uring. https://kernel.dk/io_uring.pdf, 2019" | PDF 未直接抓取 |
| S14 | search | ACM DL DOI 10.1145/2485732.2485740 | 页码未核实，未写 |
| S15 | search | NZDL/CSTR 存档；页面含 "USENIX Summer Conference June 11-15, 1990, Anaheim" 与论文全文 | URL 较长，为存档检索链接 |
| S16 | search | researchr BibTeX：DOI 10.1145/2043556.2043564，SOSP 2011，pp.71–83 | 修正了常见误记的 DOI 后缀 |
| S17 | search | DBLP BibTeX：DOI 10.1145/945445.945450 | 页码未核实，未写 |
| S18 | search | Crossref：DOI 10.1007/s002360050048，Acta Informatica，1996-06 | 页码未核实，未写 |
| S19 | search | Wayback 存档的 Oracle Blog "ZFS End-to-End Data Integrity"；作者 Jeff Bonwick | **年份[待核]**：未取得正式论文/技术报告元数据 |
| S20 | search | Crossref：DOI 10.1007/BF01840446，Algorithmica 1986 | |
| S21 | search | 维基百科 diff 条目引注给出 cs.dartmouth.edu/~doug/diff.pdf，CSTR 41，1976-06 | |
| S22 | search | Crossref API 结果：DOI 10.1145/357401.357404，作者 Tichy；Google Scholar：TOCS 2(4):309–321, 1984 | |
| S23 | search | 论文 PDF 直链 daemonology.net/papers/bsdiff.pdf（正文可读），题名 "Naive Differences of Executable Code" | |
| S24 | search | MIT DSpace 参考文献：IBM J. Res. Dev. 31(2):249–260, DOI 10.1147/rd.312.0249 | |
| S25 | search | 引用页：SIAM J. Comput. 6(2):323–350, DOI 10.1137/0206024 | |
| S26 | search | 学位论文引注：CACM 20(10), DOI 10.1145/359842.359859, pp.762–772 | |
| S27 | search | Mendeley 书目：DOI 10.1109/dsn.2004.1311885 | 页码未核实，未写 |
| S28 | search | IETF BibXML 记录：DOI 10.6028/NIST.FIPS.180-4 + nvlpubs PDF URL；FIPS 180-4 为 2015 修订版 | |
| S29 | fetch | RFC Editor info 页 HTTP 200：RFC 1321, R. Rivest, 1992-04, Informational，链接至 RFC 6151 | |
| S30 | search | FIDO 规范参考文献给出 nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf | DOI 未核实，未写 |
| S31 | search | DBLP BibTeX：DOI 10.1007/0-387-34805-0_21 | |
| S32 | search | Internet Archive 书目页（题名/副题/作者/2017） | 出版社页未核实 |
| S33 | fetch | sqlite.org/atomiccommit.html HTTP 200；含 journal/fsync 顺序、powersafe overwrite、safe append、Broken Locking/Incomplete Disk Flushes 等章节；页面更新日期 2026-04-21 | 链接 `wal.html`、`psow.html`、`howtocorrupt.html` 均在抓取页面内出现 |
| S34 | search + fetch(链接) | sqlite.org/howtocorrupt.html 直接命中；且由 S33 抓取页面内的超链接确认路径 | 未单独抓取正文 |
| S35 | search | 学习资料引用 PDF：people.freebsd.org/~lstewart/articles/cpumemory.pdf，114 页 | |
| S36 | search | IEC Webstore 68285：ISO/IEC 14882:2020 Programming languages — C++ | C18 官方页面未核实，文中已注明 |
| S37 | search | isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines.md 直接命中 | |
| S38 | search | CMU SEI 新站页面：SEI CERT C++ Coding Standard（scope 页说明 C++14 基线） | |
| S39 | search + fetch | CWE-22、362、367、377 的 definitions 页 URL 均直接出现；CWE-377 页面标题含 "DEPRECATED" | 377 已废弃这一事实来自搜索结果 |
| S40 | search | DBLP BibTeX：DOI 10.1145/2408776.2408794，CACM | 页码未核实，未写 |
| S41 | 索引 | man7 section 2 目录含 renameat2.2.html（脚本校验 True） | |
| S42 | search | man7 symlink(7) 页面直接命中 | |
| S43 | search | man7 path_resolution(7) 页面直接命中（另有 @@man-pages 版本同页） | |
| S44 | search | man7 io_uring(7) 页面直接命中 | |
| S45 | search | man7 splice(2) 页面直接命中 | |
| S46 | search | man7 fallocate(2) 页面直接命中 | |
| S47 | search | man7 memmem(3) 页面直接命中（GNU 扩展说明见页面） | |
| S48 | search | learn.microsoft.com/…/naming-a-file 的 fi-fi 本地化页直接命中（含 `\\?\`、Unicode 文件名说明） | en-us 同路径 |
| S49 | search | learn.microsoft.com/…/nf-winbase-replacefilew 的 ko-kr 本地化页直接命中 | en-us 同路径 |
| S50 | search | unicode.org/reports/tr15/tr15-32.html 直接命中（UAX #15 修订稿） | 引用稳定入口 `/reports/tr15/` |
| S51 | search | rfc-editor.org/info/rfc3629/ 直接命中 | |
| S52 | search | git-scm.com/docs/pack-format 直接命中（ofs-delta/ref-delta 说明） | |
| S53 | fetch(父页) | 由 S33 抓取页面内 `wal.html` 超链接确认 sqlite.org/wal.html 存在 | |
| S54 | search + fetch(父页) | www2.sqlite.org/psow.html 直接命中；S33 页面内 `psow.html` 链接确认 | |
| S55 | fetch | cwe.mitre.org/data/definitions/190.html HTTP 200（CWE 5.0） | |
| S56 | search | cwe.mitre.org/data/definitions/476.html 直接命中 | |
| S57 | search | cwe.mitre.org/data/definitions/415.html 直接命中 | |
| S58 | fetch(父页) | RFC 1321 抓取页面内 "This RFC was updated, see RFC 6151" 链接至 /info/rfc6151/ | 未单抓 RFC 6151 正文 |
| S59 | search | DBLP BibTeX：DOI 10.1145/1095810.1095830，SOSP 2005 | 页码未核实，未写 |
| S60 | search | open-std P0323R9 页面直接命中 | 最终 C++23 采纳版本为 R12，未核实其链接，故只引 R9 |

## 2. 未写入 / 降级项

- **S19**：仅存 Oracle 博客存档（Wayback 快照 2012-04-03），作者 Jeff Bonwick；未取得"Bonwick et al."正式技术报告的年份/机构。正文标 `[待核]`，未编造年份与 URL。
- **S36 的 C18 部分**：未核实 ISO/IEC 9899:2018 的官方页面 URL，正文只给 C++20 的 IEC 页面并注明。
- **S30**：未核实 FIPS 202 的 DOI（常见记法为 10.6028/NIST.FIPS.202，但本轮无实证），只写 nvlpubs PDF。
- **S13**：未直接抓取 kernel.dk PDF（引用链来自 FAST'26 论文参考文献）。
- 已放弃的候选：FAST'10 "End-to-End Data Integrity for File Systems: A ZFS Case Study"（仅 ACM 主题页出现，未取得可验证 PDF/DOI，未写入）；`posix_fadvise(2)`、`PathCchCanonicalizeEx`、`GetFinalPathNameByHandleW`（未核实 URL，未写入，S41–S60 名额让给已核实条目）。

## 3. 元数据修正汇总

- S05 DOI 应为 `10.1145/989.990`（TOCS 2(3):181–197）。
- S16 DOI 应为 `10.1145/2043556.2043564`（pp.71–83）。
- S22 DOI 应为 `10.1145/357401.357404`（TOCS 2(4):309–321）。
- S21 为 Bell Labs CSTR 41（1976-06），链接为 cs.dartmouth.edu 存档。
- S08 改用 IIT Delhi 课程存档 PDF（原始出处未溯源）。
- 页码只保留实证过的：S05（181–197）、S09（21–34）、S10（433–448）、S11（1–14）、S16（71–83）、S25（323–350）、S26（762–772）、S22（309–321）、S24（249–260）、S15（USENIX 1990 会议日期）。

## 4. 篇幅与结构

- 交付文件：`ai/file-class/drafts/06-filesystem-literature.md`（UTF-8 无 BOM，已校验无 U+FFFD 替换字符）。
- 结构：§0 导读与核实摘要、§1 文献条目 60 条（S01–S60）、§2 六个专题综述（每节汉字 325–403，均在 300–600 区间）、§3 文献→分区/函数映射表（60 行）、§4 核实结论与待办、§5 分区引用建议 + 已知缺陷 F-01…F-20 推荐引用、§6 核实方法与局限、§7 关键语义对照速查（POSIX/Windows/Cfile）、§8 维护与复核约定。
- 规模：汉字 8082 个；按"汉字 + 中文标点 + 英文词元"的 Word 式口径约 12400 字（任务要求 8000–15000 字）；文件总字符 31511（其中 73 个 http(s) 链接占大头）。
- 链接数：73 个 http(s) 链接、60 条文献（部分条目并列多个官方页）。
