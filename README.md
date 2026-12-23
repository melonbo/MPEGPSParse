# MPEGPSParse

一个基于 **Qt 5 / C++** 的桌面工具，用于**手工按位解析 MPEG-2 节目流（Program Stream, ISO/IEC 13818-1）**，并以表格、字段树和十六进制三种视图展示解析结果。

![1](.\doc\1.jpg)

## 功能特性

- **按 Pack 拆分**：以 `00 00 01 BA`（Pack Start Code）为分隔符，把整个 `.ps` 文件切成一个个 Pack。

- **头部解析**：解析每个 Pack 内的
  - Pack Header（`000001BA`，含 SCR 系统时钟参考）
  - System Header（`000001BB`）
  - Program Stream Map / PSM（`000001BC`，含 program / elementary stream 描述符）
  - PES Header（`000001Ex/Cx` 等，含 PTS/DTS）
  
- **一个 Pack 内多 PES 遍历**：自动读取同一 Pack 中的全部 PES 包（有界包按 `PES_packet_length` 精确跳位，无界视频包扫描下一个起始码）。

- **三视图联动**：
  - 左侧表格列出每个 Pack 的 `offset / len / ps / sys / psm / pes` 头部长度；解析失败的行整行标红。
  - 中间字段树展示选中 Pack 的全部头部字段（含描述符负载的十六进制）。
  - 右侧 `QTextBrowser` 展示选中 Pack 前 200 字节的 hex dump。
  
  


