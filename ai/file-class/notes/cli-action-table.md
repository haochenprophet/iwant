| # | 命令 | 参数（帮助表原文） | 类型 |
| ---: | --- | --- | --- |
| 1 | `read` | `read <FileName>` | 旧 |
| 2 | `cat` | `cat  <FileName> [start] [size] [DisplayType={string,hex,hex_offset}]` | 旧 |
| 3 | `cut` | `cut  <FileName> [start] [size] [outfilename]` | 旧 |
| 4 | `copy` | `copy <FileName> [outfilename]` | 旧 |
| 5 | `cp` | `cp   <FileName> [outfilename]` | 旧 |
| 6 | `create` | `create <FileName>` | 旧 |
| 7 | `add` | `add   <FileName>` | 旧 |
| 8 | `remove` | `remove <FileName>` | 旧 |
| 9 | `rm` | `rm   <FileName>` | 旧 |
| 10 | `delete` | `delete <FileName>` | 旧 |
| 11 | `del` | `del   <FileName>` | 旧 |
| 12 | `rename` | `rename <OldFileName> [NewFileName]` | 旧 |
| 13 | `rn` | `rn   <OldFileName> [NewFileName]` | 旧 |
| 14 | `move` | `move   <OldFileName> [NewFileName]` | 旧 |
| 15 | `mv` | `mv   <OldFileName> [NewFileName]` | 旧 |
| 16 | `exist` | `exist <FileName>` | 旧 |
| 17 | `ex` | `ex   <FileName>` | 旧 |
| 18 | `size` | `size <FileName>` | 旧 |
| 19 | `sz` | `sz   <FileName>` | 旧 |
| 20 | `merge` | `merge file[1] ... file[n] OutputFilename` | 旧 |
| 21 | `+` | `+ file[1] ... file[n] OutputFilename` | 旧 |
| 22 | `replace` | `replace   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file> [end_find] [1/0 1:replace_end 0:no replace]` | 旧 |
| 23 | `rp` | `rp   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file or L:line> [end_find] [1/0 1:replace_end 0:no replace]` | 旧 |
| 24 | `compare` | `compare   <FileName1> <FileName2>` | 旧 |
| 25 | `fc` | `fc  <FileName1> <FileName2>` | 旧 |
| 26 | `insert` | `insert   <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>` | 旧 |
| 27 | `ins` | `ins  <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>` | 旧 |
| 28 | `checksum` | `checksum   <FileName>` | 旧 |
| 29 | `chksum` | `chksum  <FileName>` | 旧 |
| 30 | `crc` | `crc   <FileName> [math]` | 旧 |
| 31 | `md5` | `md5   <FileName> [before_print] [after_print]` | 旧 |
| 32 | `find` | `find <dir> <term>` | 旧 |
| 33 | `fd` | `fd <dir> <term>` | 旧 |
| 34 | `find_relpace` | `find_relpace <dir> <term> <find_string> <target_strring>` | 旧 |
| 35 | `fr` | `fr <dir> <term> <find_string> <target_strring>` | 旧 |
| 36 | `list` | `list <dir> <term>` | 旧 |
| 37 | `ls` | `ls <dir> <term>` | 旧 |
| 38 | `dir` | `dir <dir> <term>` | 旧 |
| 39 | `ll` | `ll <dir> <term>` | 旧 |
| 40 | `different` | `different   <FileName1> <FileName2>` | 旧 |
| 41 | `diff` | `diff  <FileName1> <FileName2>` | 旧 |
| 42 | `swap` | `swap   <source_file> <target_file> <start_offset> <size> [out_file]` | 旧 |
| 43 | `sw` | `sw     <source_file> <target_file> <start_offset> <size> [out_file]` | 旧 |
| 44 | `write` | `write <FileName> <Text>` | 新 |
| 45 | `append` | `append <FileName> <Text>` | 新 |
| 46 | `truncate` | `truncate <FileName> <Size>` | 新 |
| 47 | `touch` | `touch <FileName>` | 新 |
| 48 | `stat` | `stat <Path>` | 新 |
| 49 | `type` | `type <Path>` | 新 |
| 50 | `times` | `times <Path> [UnixTime]` | 新 |
| 51 | `chmod` | `chmod <Path> <Mode>` | 新 |
| 52 | `head` | `head <FileName> [Lines]` | 新 |
| 53 | `tail` | `tail <FileName> [Lines]` | 新 |
| 54 | `wc` | `wc <FileName>` | 新 |
| 55 | `od` | `od <FileName> [Offset] [Length]` | 新 |
| 56 | `grep` | `grep <FileName> <Pattern>` | 新 |
| 57 | `mkdir` | `mkdir <DirName> [-p]` | 新 |
| 58 | `rmdir` | `rmdir <DirName>` | 新 |
| 59 | `walk` | `walk <DirName>` | 新 |
| 60 | `tree` | `tree <DirName> [--depth N] [--follow] [--no-hidden] [--attrs] [--json] [--sort name|size|mtime|none] [--limit N]` | 新 |
| 61 | `glob` | `glob <DirName> <Pattern>` | 新 |
| 62 | `sha256` | `sha256 <FileName>` | 新 |
| 63 | `verify` | `verify <FileName> <Hex>` | 新 |
| 64 | `cmp` | `cmp <FileName1> <FileName2>` | 新 |
| 65 | `realpath` | `realpath <Path>` | 新 |
| 66 | `normalize` | `normalize <Path>` | 新 |
| 67 | `basename` | `basename <Path>` | 新 |
| 68 | `dirname` | `dirname <Path>` | 新 |
| 69 | `ext` | `ext <Path>` | 新 |
| 70 | `join` | `join <DirName> <Name>` | 新 |
| 71 | `temp` | `temp <Path>` | 新 |
| 72 | `du` | `du <DirName>` | 新 |
| 73 | `ftree` | `ftree <command> <dir> [args] [options]  (tree|stat|find|lca|hash|check|mkdir|touch|remove|rename|chmod|times; see --help)` | 新 |
