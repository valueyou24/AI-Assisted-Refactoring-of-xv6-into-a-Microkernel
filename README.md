<div align="center">
  <a href="https://www.scuec.edu.cn/xxkg/xxbs.htm"><img src="docs/readme/scuec.png" width="318" alt="中南民族大学"></a>
  <h1>Proj7-Deep</h1>
  <p><strong>AI 辅助的 xv6 微内核化重构</strong><br>
    中南民族大学 &nbsp;·&nbsp; DeepSystem</p>
  <p>
    <a href="evidence/README.md"><img src="docs/readme/validation.png" width="466" alt="CPU: RISC-V / LoongArch · FS: xv6 / ext2 / FAT32 · QEMU: 36 / 36 passed"></a>
  </p>
  <p><a href="docs/DeepSystem-Report.pdf">技术报告</a> &nbsp;·&nbsp; <a href="docs/DeepSystem-Progress.pptx">汇报 PPTX</a> &nbsp;·&nbsp; <a href="docs/DeepSystem-Progress.pdf">汇报 PDF</a> &nbsp;·&nbsp; <a href="demo/Proj7-Deep.mp4">本地视频</a> &nbsp;·&nbsp; <a href="https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp">百度网盘</a> &nbsp;·&nbsp; <a href="docs/RUN.md">快速上手</a> &nbsp;·&nbsp; <a href="docs/README.md">文档索引</a></p>
  <p><strong>简体中文</strong> &nbsp; / &nbsp; <a href="README_EN.md">English</a></p>
</div>

---

**文件服务在创建文件后、回复前崩溃，应用还能从原来的位置继续读写吗？** 在本项目的故障实验中，未提交的新文件没有出现在目录里，原有文件的读描述符仍从第二个字节开始，读回了 `BCCC`。应用没有重新打开文件，虚拟机也没有重启。

本项目以北航 HandsoMeOS 为基础，将文件系统、块设备请求构造和终端行处理迁移到三个独立的用户态进程。内核通过同步 IPC 传递请求，保存上一次确认的状态，并在服务异常或超时时取消在途请求。**RISC-V 和 LoongArch 各通过 18 组 QEMU 验证，共 36 组。**

| 项目 | 内容 |
| --- | --- |
| 赛事 | 2026 年全国大学生计算机系统能力大赛 · 操作系统设计赛 · 中西部与华南区域赛 · 功能挑战赛道 |
| 赛题 | **proj7** · AI-Assisted Refactoring of xv6 into a Microkernel |
| 仓库 | [GitHub](https://github.com/valueyou24/AI-Assisted-Refactoring-of-xv6-into-a-Microkernel) · `main` &nbsp; / &nbsp; [比赛归档](https://gitlab.eduxiji.net/T2026105249913939/project3328599-430001) · `master` |
| 参赛团队 | 中南民族大学 · [DeepSystem 分工与进度](docs/PROGRESS.md) |
| 实现与平台 | C、必要的架构汇编 · QEMU RISC-V 64 / LoongArch 64 · xv6、ext2、FAT32 |
| 演示定位 | 全长 12 分 04 秒。01:04 看系统边界，06:08 看提交前故障，08:27 看三核复验，10:48 看性能对照 |

### 演示视频

[**打开本地 MP4**](demo/Proj7-Deep.mp4) · [百度网盘观看或下载](https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp)（提取码 `8gkp`） · [视频章节](demo/chapters.txt) · [中文字幕](demo/DeepSystem.srt)

离线观看时，用支持 HEVC 的播放器打开 `demo/Proj7-Deep.mp4`。1080p 原片约 134 MiB，通过 [Git LFS](https://git-lfs.com/) 保存。如果下载到的只是一个很小的文本文件，请在克隆后的仓库目录运行 `git lfs pull`，也可以直接从百度网盘下载原片。

视频由真实 QEMU 串口日志、源码节选和架构图编排，配有中文旁白。需要连续运行演示时，可按 [现场操作指南](docs/DEMO.md) 在本机复现。

[六项赛题要求与证据](docs/REVIEW.md) · [故障断言源码](src/user/deepcheck.c#L40-L57) · [逐项运行日志](evidence/README.md)

## 1. 从一条文件读取看重构前后的区别

![北航基线与 Proj7-Deep 对照。应用接口保持不变，路径解析、缓存和块请求构造迁入用户进程，设备传输保留在内核。](docs/boundary.png)

**图 1　权限边界的变化。** 虚线以上是用户态。原来的 `cat` 仍调用 `open` 和 `read`，改造后内核把路径交给 volume。缓存未命中时，volume 通过内核向 drive 发出块请求。drive 计算扇区并构造描述符，内核核对请求方向与范围后才允许设备传输。这样可以分别验证文件系统逻辑和访问设备的权限。

### 三个服务如何协作

![应用经内核端口访问 volume、drive、line，底层分别连接 VirtIO 块设备与串口。](docs/architecture.png)

**图 2　文件与终端的两条路径。** 图中箭头表示逻辑请求和回复。跨进程传递的数据都经过内核端口。三个服务的 ELF 作为只读数据嵌入内核，启动时分别装入独立页表，因此启动文件服务不依赖已经可用的根文件系统。

| 服务 | 用户态负责 | 内核保留 | 可复核的行为 |
| --- | --- | --- | --- |
| [volume](src/service/volume.c) | 路径、挂载、inode、三种后端、缓存与待写块 | 文件描述符、共享偏移、回复检查点 | [跨盘复制](evidence/riscv/public_vfs.txt) · [重挂载读回](evidence/loongarch/remount_io.txt) |
| [drive](src/service/drive.c) | 分区寻址、扇区号、VirtIO 请求头与描述符链 | [授权校验](src/kernel/virtio_disk.c)、DMA、设备寄存器、中断 | 没有获准访问任何扇区时，即使读链格式正确也必须拒绝 |
| [line](src/service/line.c) | 行编辑、回显、退格、EOF 和行缓冲 | UART、原始字节队列与中断 | [恢复后 shell 继续处理命令](evidence/loongarch/recover.txt) |

[端口实现](src/kernel/port.c) 按票号服务等待者，每个端口同一时刻只处理一条请求。[消息结构](src/kernel/port.h) 包括 288 字节头和最多 4096 字节负载。文件系统用编号指代打开的对象，应用不能直接解引用服务内存。

要确认迁移是否生效，可将 [ELF 审计](evidence/audit.txt) 与 [运行日志](evidence/riscv/recover.txt) 对照。前者检查内核符号、服务段权限及嵌入字节，后者记录三个不同 PID 的启动、陷阱和恢复。具体装载过程见 [设计说明](docs/DESIGN.md)。

## 2. 如何证明恢复后没有丢失文件偏移

![volume 在回复前异常，内核取消请求，恢复已确认状态，旧句柄继续用于下一次请求。](docs/recovery.png)

**图 3　写入何时生效。** 橙色区域内，volume 已完成本次创建的内存修改，但写集尚未提交给设备。内核此时可以丢弃暂存内容并恢复上次确认的状态。绿色路径展示后续请求如何经原句柄写入，再更新检查点。

[deepcheck.c](src/user/deepcheck.c) 用两次独立打开区分读、写偏移，按以下顺序验证应用看到的结果。

| 阶段 | 操作 | 通过条件 |
| --- | --- | --- |
| 建立起点 | 写入 `AB`，用第二个描述符读走 `A` | 读偏移为 1，写偏移为 2 |
| 提交前故障 | volume 创建 `.rollback` 并生成写集，在回复前触发异常 | 调用失败，恢复后找不到 `.rollback` |
| 连续恢复 | 依次触发 volume、drive、line 异常，每次恢复后用原写描述符追加 `C` | 文件内容为 `ABCCC`，原读描述符从偏移 1 读出 `BCCC` |
| 超时与探测 | drive 进入忙循环，定时器取消请求后再次探测 | 驱动能继续响应，未授权读请求仍被拒绝 |

`BCCC` 由程序内部逐字节比较。串口在全部检查通过后打印 `DEEPCHECK PASS`。三核连续运行三轮后，每个架构上的 volume、drive、line 分别恢复 **3、6、3 次**。drive 每轮额外经历一次超时。随后仍能读回 `EXT2_LIVE` 和 `FAT_LIVE`。

[查看 RISC-V 故障全过程](evidence/riscv/recover.txt) · [查看 LoongArch 故障全过程](evidence/loongarch/recover.txt)

**恢复范围。** 本设计保护单次请求在提交前的状态。已经提交的分片或已交给设备的部分写入无法靠内存快照撤销。整机重启会丢失进程和内存检查点，xv6 的掉电日志回放另行测试。ext2 和 FAT32 没有新增掉电日志。

![三个服务在两架构上的逐轮恢复次数](docs/figures/rounds.png)

**逐轮复核。** 图中两条曲线分别表示 drive，以及数值相同的 volume 和 line。三轮后两端各有 12 次重置，每次重置都对应一次请求取消。文件内容如何随故障变化见 [字节与偏移图解](docs/CODE.md)。

[查看写入各阶段的恢复边界](docs/figures/commit-window.png)。例如，4 KiB 写入会拆成两次请求。如果前 3 KiB 成功、后 1 KiB 失败，调用可能返回 −1，偏移却已前进。这是依据[分片代码](src/kernel/file.c#L137-L154)推导的情况，未单独注入该故障。

## 3. 回归测试覆盖了什么

| 验证组 | RISC-V | LoongArch | 检查重点 |
| --- | --- | --- | --- |
| 单核 rev5 | [63/63](evidence/riscv/quick.txt) · [69/69](evidence/riscv/full.txt) | [63/63](evidence/loongarch/quick.txt) · [69/69](evidence/loongarch/full.txt) | 快速、完整集合及结束标志 |
| 三核 rev5 | [63/63](evidence/riscv/quick3.txt) · [69/69](evidence/riscv/full3.txt) | [63/63](evidence/loongarch/quick3.txt) · [69/69](evidence/loongarch/full3.txt) | 在并发调度条件下重复两套回归 |
| 北航扩展 | [10/10](evidence/riscv/summary.txt) | [10/10](evidence/loongarch/summary.txt) | VFS、错误路径、挂载、持久性和三核读写 |
| 服务恢复 | [3 轮通过](evidence/riscv/recover.txt) | [3 轮通过](evidence/loongarch/recover.txt) | 每轮三次异常、一次超时，检查旧描述符和挂载数据 |
| 整机中断 | [3/3](evidence/riscv/logstress.txt) | [3/3](evidence/loongarch/logstress.txt) | forphan、dorphan 孤儿回收与 logstress 日志回放 |

每架构的 18 组由 4 组 rev5、10 组扩展、1 组连续恢复、3 组整机中断组成。快速集合包含在完整集合中，北航 test_baseline 与快速集合重合，均按实际执行组数统计。[证据索引](evidence/README.md) 可逐项查看 36 份日志。

实测采用 Windows、Zig 0.14.1 和 QEMU 11.1.4。来宾运行原有测例，宿主机使用适配后的 Python 驱动。未在本机另跑 GNU/Linux 官方完整评测流程，以上为本地复测结果。

## 4. 性能变化与设计取舍

![两架构三文件系统的命令耗时中位数。五组缩短，LoongArch 的 xv6 根盘增加 8.6%。](docs/benchmark.png)

**图 4　基线与改造版的端到端耗时。** 蓝色为北航基线，绿色为 Proj7-Deep，横轴从零开始，越短越好。两版交替执行 `vfsbench PATH 2 64`，每个组合各取五次的中位数。计时从宿主机发送命令开始，到再次收到 shell 提示符结束，包含程序装载、文件操作和串口输出。

- **FAT32 的变化最大。** RISC-V 从 1789.50 ms 降至 983.84 ms，LoongArch 从 1709.51 ms 降至 953.96 ms。ext2 两端也分别缩短 26.4% 和 22.5%。
- **xv6 根盘的结果随架构变化。** RISC-V 缩短 11.7%，LoongArch 从 1582.55 ms 增至 1719.31 ms，增加 **8.6%**。这个退化在两轮测试中都出现。
- **可能的原因还需要单独实验。** ext2 与 FAT32 可以合并同一请求内的重复块写，xv6 保留日志写入顺序。IPC、调度和检查点复制也会增加开销。当前实验无法分离各项贡献，短文件命令耗时也不能代表真机吞吐。

视频 10:48 使用 [第一轮数据](evidence/timings.csv)，当时宿主机另有 QEMU 任务。图 4 使用 [独立复测数据](evidence/timings-serial.csv)，两轮负载不同，分别报告。见 [两轮完整表格、基线构建和复算方法](docs/RESULTS.md)。

[查看各组五次实测值的分布图](docs/figures/samples.png)。同一架构和文件系统内按相同轮次配对，独立复测的 30 对中有 25 对耗时缩短，其余 5 对均来自 LoongArch 根盘。样本只有五轮，不能据此推断其他工作负载。

### 内核少了多少行，整个项目又增加了多少？

![北航基线与改造版的内核、服务和其余文件行数](docs/figures/source-balance.png)

七个文件从内核迁至服务目录，其中四个文件内容完全不变。内核目录减少 4,191 行，整个 `src` 净增 587 行（+3.1%）。统计包含空行、注释和构建文件。[查看分项与复算方法](docs/REVIEW.md)

### 与同类方案相比

本项目把文件偏移、暂存写和恢复检查点放在同一个请求边界上验证。volume 仅保存跨请求有效的状态，缓存和未提交写集在恢复时重建。两端实际保存量分别为 11,128 和 11,152 字节，约占各自可写段的 5.2%。这衡量的是每次复制的数据量，内核仍为每个端口预留 32 KiB。

部分同类方案使用独立的用户态监督进程。本项目由内核直接执行固定的三服务恢复策略，减少一个常驻进程，代价是策略与内核耦合更紧。每个端口的单消费者模型也限制了并行度。与其他参赛方案的比较限于公开设计说明，性能对照仅使用本地重建的北航基线。[同类方案来源与代码增删统计](docs/RESULTS.md)

## 5. 如何复现

**只检查已归档的证据**时，在仓库根目录执行以下命令即可。脚本使用 Python 标准库，重新检查日志、计数并复算两轮性能数据，不启动 QEMU。

```sh
python tools/check_evidence.py
```

**运行双架构现场演示**前，按 [运行手册](docs/RUN.md) 准备 Python、Zig 0.14.1、Perl 和两种 QEMU 模拟器。Windows PowerShell 可直接执行以下命令。

```powershell
.\Run-Deep.ps1 -Arch riscv -Action build
.\Run-Deep.ps1 -Arch riscv -Action demo
.\Run-Deep.ps1 -Arch loongarch -Action build
.\Run-Deep.ps1 -Arch loongarch -Action demo
```

每次 demo 都从临时磁盘副本启动三核系统，先挂载两个分区并写入标记，再执行一轮故障注入。正常情况下，串口末尾可见以下关键行。

```text
DEEPCHECK PASS rollback + offset + 3 faults + timeout
$ cat /mnt/check
before
$ cat /fat/check
stable
$ echo SHELL_ALIVE
SHELL_ALIVE
```

默认演示构建允许受限故障注入。关闭方式、完整回归、三核和断电测试命令见 [构建及故障定位](docs/RUN.md)。[绘图脚本](tools/readme_figures.py) 可重新生成图 1 和图 4 的 SVG，并用 `--png` 导出图 1 至图 4 的 PNG。矢量原稿包括 [边界对照](docs/boundary.svg)、[系统架构](docs/architecture.svg)、[恢复时序](docs/recovery.svg) 和 [性能对照](docs/benchmark.svg)。

## 6. 代码与资料索引

何航（队长）负责架构设计与代码优化，张亚宁负责代码审查和结果复现，陈佩负责文档审查。项目基于 MIT xv6-riscv rev5 与北航 HandsoMeOS 实现，保留上游后端、移植代码和测试材料的来源与许可。

| 查阅内容 | 入口 |
| --- | --- |
| 设计与分析 | [设计与实现](docs/DESIGN.md) · [关键代码走读](docs/CODE.md) · [性能及同类方案对比](docs/RESULTS.md) |
| 内核与用户服务 | [内核](src/kernel/) · [服务进程](src/service/) · [用户程序](src/user/) |
| 测试与实验 | [北航测试编排](tests/) · [构建与验证工具](tools/) · [运行记录](evidence/README.md) |
| 研发过程 | [调试与解决记录](docs/DEVLOG.md) · [AI 工具版本、关键提示与核验方式](docs/AI.md) |
| 版本与许可 | [北航 HandsoMeOS](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748) `41290d3` · [来源说明](docs/compliance.md) · [BSD-2-Clause](LICENSE) · [MIT](src/LICENSE) |

本仓库导入提交为 `dfe18a2`，被测运行时代码为 `dd0873d`。后续提交补充文档、图表、实测证据和演示材料。复现北航性能基线时请保留完整 Git 历史。

校徽与中英文校名组合取自[中南民族大学学校标识](https://www.scuec.edu.cn/xxkg/xxbs.htm)。

**简体中文** · [English](README_EN.md)
