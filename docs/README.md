# Proj7-Deep 技术资料

[项目首页](../README.md) · [技术报告 PDF](DeepSystem-Report.pdf) · [进展汇报 PPTX](DeepSystem-Progress.pptx) · [汇报 PDF](DeepSystem-Progress.pdf) · [视频与现场演示](DEMO.md)

**现场查阅**　12 页汇报的第 4–6 页讲服务边界、代码规模与 IPC，第 7–8 页演示故障恢复，第 9–10 页对照回归与性能。PPTX 含逐页讲者备注，PDF 适合直接投屏。17 页技术报告的第 15–16 页给出写入失败示例和代码规模的复算口径。

| 查阅方向 | 文档与证据 |
| --- | --- |
| 赛题验收 | [六项任务、故障边界与规模复算](REVIEW.md) · [测试记录](../evidence/README.md) |
| 设计目标和实现 | [总体设计](DESIGN.md) · [代码走读](CODE.md) · [启动、端口和权限](../src/kernel/port.c) |
| 进度与协作 | [团队分工及里程碑](PROGRESS.md) · [开发问题与解决方法](DEVLOG.md) |
| 运行和复现 | [环境、构建与测试](RUN.md) · [36 组日志](../evidence/README.md) · [视频章节与测试对照](DEMO.md) |
| 功能、性能和创新 | [实验报告与同类方案比较](RESULTS.md) · [审计输出](../evidence/audit.txt) |
| 开发工具和归属 | [AI 使用过程](AI.md) · [源码树说明](../src/README.md) · [第三方来源与许可](compliance.md) |

## 图表原稿与依据

| 内容 | 矢量原稿 | 数据和设计依据 |
| --- | --- | --- |
| 重构前后边界 | [图解](boundary.svg) | 北航基线与本次服务职责 |
| 双路径架构 | [图解](architecture.svg) | 服务角色及设备接口 |
| 端口时序 | [图解](figures/port.svg) | rpc、sys_serve 与 finish |
| 提交前后 | [中文](figures/commit-window.svg) · [English](figures/commit-window-en.svg) | 暂存写、逐块下发、保存检查点的先后顺序 |
| 代码规模 | [中文](figures/source-balance.svg) · [English](figures/source-balance-en.svg) | [两个 Git 版本的逐目录物理行数](REVIEW.md) |
| 服务恢复 | [图解](recovery.svg) | DISCARD、restart 与 flush |
| 检查点大小 | [图解](figures/state.svg) | 两端 volume 的 ELF 可写段与文件段大小 |
| 文件字节变化 | [图解](figures/offset.svg) | deepcheck 在两次独立打开后的断言 |
| 三轮恢复计数 | [图解](figures/rounds.svg) | 两端 recover.txt 的每轮统计行 |
| 端到端耗时 | [图解](benchmark.svg) | timings-serial.csv 各组中位数 |
| 五次实测分布 | [图解](figures/samples.svg) | 同一 CSV 的 60 个实测值。纵向错开仅为区分重叠点 |
