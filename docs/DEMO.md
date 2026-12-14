# 演示视频与现场操作

[项目首页](../README.md) · [MP4 成片](../demo/Proj7-Deep.mp4) · [字幕](../demo/DeepSystem.srt) · [全部章节](../demo/chapters.txt)

## 成片

片长约 12 分 04 秒，1920 × 1080，H.264 视频和 AAC 中文合成旁白。采用真实 QEMU 运行日志、源码节选与原创架构图编排回放。镜头为便于阅读做过截取，完整命令和上下文可从 [证据索引](../evidence/README.md) 查看。视频中的第一轮性能数据和后续独立复测分别列在 [报告](RESULTS.md) 中。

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

MP4 的 SHA-256 为 `0f9b87a8094b1152d62e43cc8c499d1f2ccf0847bd219f52e7f1466860db3706`。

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

## 比赛平台交付

将 MP4 上传至参赛队百度网盘，创建可供评审访问的分享链接，注明必要的提取码和有效期。用未登录窗口测试播放或下载，随后将链接写回仓库首页并通过 HTTPS 推送 master。竞赛页面的“提交 GitLab 仓库”会对当时的 master 归档。归档后核对页面时间与下载包中的 README、代码和视频入口。
