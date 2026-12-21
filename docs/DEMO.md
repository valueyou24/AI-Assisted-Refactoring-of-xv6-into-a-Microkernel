# 演示视频与现场操作

[项目首页](../README.md) · [本地 MP4](../demo/Proj7-Deep.mp4) · [百度网盘](https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp) · [字幕](../demo/DeepSystem.srt) · [全部章节](../demo/chapters.txt)

## 成片

片长约 12 分 04 秒，1920 × 1080，30 帧/秒，H.265（HEVC）视频和 AAC 中文旁白。采用真实 QEMU 运行日志、源码节选与原创架构图编排回放。镜头为便于阅读做过截取，完整命令和上下文可从 [证据索引](../evidence/README.md) 查看。视频中的第一轮性能数据和后续独立复测分别列在 [报告](RESULTS.md) 中。

| 时间 | 建议关注 |
| --- | --- |
| 00:00–01:04 | 问题、双架构启动与三个 PID |
| 01:04–02:42 | 系统边界、用户权限与消息排队 |
| 02:42–04:24 | 文件偏移、执行和跨盘复制 |
| 04:24–05:35 | 驱动授权与终端恢复 |
| 05:35–07:53 | 快照、提交前回滚、原描述符读写、异常和超时 |
| 07:53–09:37 | 挂载、并发与跨启动复验 |
| 09:37–10:48 | 整机中断后的回放、测试完整性 |
| 10:48–12:04 | 性能、限制和复现实验 |

仓库内视频与网盘原片的 SHA-256 均为 `78e1c0cc7acd8458642359a63d537a01903e99c85319da58d70ebba97b6cf606`。

## 演示条件与证据对照

Windows x64 主机使用 Python 3.14、Zig 0.14.1、Perl 和 QEMU 11.1.4。RISC-V 使用 128 MiB 内存和 VirtIO MMIO，LoongArch 使用 1 GiB 和 VirtIO PCI。两端均以 virt 机型启动。演示命令使用 3 核，性能实验使用 1 核。镜像含 xv6、ext2、FAT32 三个分区。

| 视频起点 | 观察对象 | 判断结果的方法 |
| --- | --- | --- |
| 00:31 | 双架构冷启动 | 对照 [ELF 审计](../evidence/audit.txt)，三个 PID 出现在 shell 之前 |
| 03:16 | 挂载目录执行与复制 | 对照 [语义测试](../evidence/loongarch/semantics.txt) 和 [公开测试](../evidence/riscv/public_vfs.txt)，检查四次复制及完整结束标志 |
| 04:24 | 设备访问与终端 | 同时查看 [drive 的无授权探测](../src/service/drive.c) 和 [终端服务](../src/service/line.c) |
| 06:08 | 创建请求中断 | 比较 [字节变化](figures/offset.png) 与 [断言代码](../src/user/deepcheck.c)。程序通过后仅输出整轮成功 |
| 07:18 | 服务异常与超时 | 检查 [逐轮计数](figures/rounds.png) 和两个挂载点的原标记 |
| 08:27 | 三核并发 | 查看 [成功次数与文件尺寸](../evidence/riscv/smp.txt)，确认无短写 |
| 09:04 | 重新启动与日志回放 | 正常重启检查文件内容，强制中断检查 [孤儿回收](../evidence/loongarch/dorphan.txt) 与 [日志回放](../evidence/riscv/logstress.txt) |
| 10:11 | 回归与性能 | 查看 [测试清单](../evidence/README.md)，视频采用 [第一轮数据](../evidence/timings.csv)，报告另列 [独立复测](../evidence/timings-serial.csv) |

## 一分钟现场验证

先按 [运行手册](RUN.md) 构建。进入项目根目录，在 PowerShell 中执行下列命令。demo 在全新临时磁盘上启动三核 QEMU，提前挂载两个文件系统并写入标记，然后注入故障。两个命令彼此独立。

```powershell
.\Run-Deep.ps1 -Arch riscv -Action demo
.\Run-Deep.ps1 -Arch loongarch -Action demo
```

1. 指出 volume、drive、line 的 PID，确认启动至 shell。
2. 在 deepcheck run 之后找三类 restored 行。drive 出现两次，第二次来自用户态忙循环超时。确认 `DEEPCHECK PASS rollback + offset + 3 faults + timeout`。若出现 FAIL、panic 或没有返回提示符，应保留整段输出定位问题。
3. 两次 cat 应读出 `before` 和 `stable`。最后一行独立的 `SHELL_ALIVE` 说明 shell 仍能执行新命令。若需展示三轮计数，使用 `python tools/verify.py riscv recover`。

## 自行补录连续操作

使用 OBS 窗口采集，仅采集终端和浏览器中的本地架构图。建议 1080p、30 fps，终端字号 22–26。提前完成构建，关闭通知，隐藏个人路径，画面内不要出现账户、令牌和报名表。先录为 MKV，结束后在 OBS 中重新封装为 MP4。

可在 `.\Run-Deep.ps1 -Arch riscv -Action shell` 启动的来宾中逐行执行下面的命令，镜头停留在故障前后计数和最后两次读回上。随后换成 loongarch 验证相同流程。退出后该次虚拟磁盘副本会被清理。

```sh
deepcheck
mkdir /mnt
mkdir /fat
mount ext2 /mnt
mount fat32 /fat
echo first > /mnt/a
echo second > /fat/b
deepcheck run
deepcheck
cat /mnt/a
cat /fat/b
echo SHELL_ALIVE
```

## 下载与本地播放

安装 [Git LFS](https://git-lfs.com/) 后，在 PowerShell 或终端中运行以下命令。已克隆仓库的用户可以直接在项目根目录执行最后一条命令。

```sh
git lfs install
git clone https://github.com/valueyou24/AI-Assisted-Refactoring-of-xv6-into-a-Microkernel.git Proj7-Deep
cd Proj7-Deep
git lfs pull --include="demo/Proj7-Deep.mp4"
```

打开[本地视频](../demo/Proj7-Deep.mp4)即可离线观看。需要外挂字幕时，在播放器中加载 [DeepSystem.srt](../demo/DeepSystem.srt)。可按[章节时间](../demo/chapters.txt)跳转到对应实验。

## 分享与归档

通过[百度网盘观看或下载最终版演示视频](https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp)（提取码 `8gkp`）。若浏览器无法预览，请下载原片后使用支持 HEVC 的播放器打开。可按上文的 SHA-256 校验下载文件。

GitHub 的 `main` 分支通过 Git LFS 提供原片。比赛平台从 GitLab 的 `master` 分支归档，参赛版通过百度网盘提供视频。

## 双架构演示实录

12 月 17 日重新构建后，分别运行了一轮三核演示。可下载 [RISC-V 记录](../evidence/recheck-1217/riscv.txt) 与 [LoongArch 记录](../evidence/recheck-1217/loongarch.txt)，按命令逐项对照。重建结果与原版本的[逐段比较](DEVLOG.md)一并保留。
