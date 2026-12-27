# 来源与许可证

## 可追溯的修改范围

[源码树来源说明](../src/README.md) · [公共头文件中的来源声明](../src/kernel/types.h) · [技术文档导航](README.md) · [版本记录](PROGRESS.md)

| 类别 | 上游或作者 | 使用方式与本队改动 |
| --- | --- | --- |
| 基础系统 | MIT xv6-riscv rev5，经北航扩展 | 复用调度、虚存、陷阱、系统调用框架和原有应用。改造服务启动、异常返回、文件代理与设备传输 |
| 北航模块 | HandsoMeOS `41290d3` | 对比 `dfe18a2` 与 `dd0873d`，block.c、ext2.c、log.c、vfs.c 迁移前后字节相同。bio.c、fs.c、fat32.c 迁移时做了适配 |
| 体系结构支持 | 北航版 HAL 及其声明的 xv6-loongarch-exp 移植来源 | 沿用平台接口，调整入口汇编、节权限、用户链接与服务陷阱路径 |
| 公开测试材料 | xv6-extend-vfs `21a6ac68`、MIT rev5 及北航测试编排 | 保留上游测试输入与断言，增加宿主机驱动、三核成功次数检查和故障测试。测试原文与本次输出分目录存放 |
| 本次开发 | DeepSystem，AI 使用见 [分轮记录](AI.md) | 编写端口、服务启动和恢复、用户态请求构造与行处理、暂存写、设备授权检查、实验和技术材料 |
| 同题方案 | [425303](https://gitlab.eduxiji.net/T2026106179913076/project3328599-425303) 与 [425137](https://gitlab.eduxiji.net/T2026900029913064/project3328599-425137) 的 README | 用于了解监督进程与句柄设计。未引入其代码、测试成绩、视频和配图 |
| 文档复核 | 同题项目 420769 的分阶段验收、424839 的恢复边界图、430435 的可靠性对照表等 | 参考如何区分测试结果与推断。新增图表依据本队代码与记录独立绘制，未复用其他队伍的代码、图片或测试数据 |
| 校徽与校名 | [中南民族大学学校标识](https://www.scuec.edu.cn/xxkg/xxbs.htm) · [项目标识图](readme/scuec.png) | 仅用于标明参赛学校。技术报告使用项目标识图，汇报封面与末页以学校标识为参考生成，详见 [AI 记录](AI.md) |
| 文档素材 | 本队源码、串口归档、ELF 审计与 CSV 样本 | 依据源码绘制结构与时序图，按各轮记录绘制统计图。录音使用中文合成语音，详见 [媒体说明](AI.md) |

## 许可文本与第三方资料

[项目首页](../README.md) · [开发记录](DEVLOG.md)

- 起点为赛题指定的 [HandsoMeOS 北航扩展版](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748/-/tree/41290d31543e3e092c146d0bfd266f3ea16b30ce)。本仓库首次提交 `dfe18a2` 留存导入内容，保留 [BSD-2-Clause 声明](../LICENSE) 和 [MIT 声明](../src/LICENSE)。原始教学系统来自 [MIT xv6-riscv rev5](https://github.com/mit-pdos/xv6-riscv/releases/tag/xv6-riscv-rev5)。
- 北航提供了 HAL、VFS、ext2、FAT32、LoongArch 移植、镜像工具和测试框架。根据其 [来源说明](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748/-/blob/41290d31543e3e092c146d0bfd266f3ea16b30ce/docs/contest/compliance.md)，LoongArch 部分参考 xv6-loongarch-exp。原有 fs、log、bio、block、vfs、ext2、fat32 等文件迁到 [服务目录](../src/service/) 并按服务运行环境调整，原模块归属不变。
- `src/tests/cmds.sh`、`src/tests/hello.c`、`src/user/test1.c`、`src/user/test2.c` 沿用北航引入的 [xv6-extend-vfs 测例](https://github.com/yanjun-wen/xv6-extend-vfs/tree/21a6ac6805e3f7309da5576423eb4feb0efc8566/tests)。版本与上游已做的注释、行尾处理见 [版本记录](../tests/VFS_TESTS_PIN.txt)。对应许可见 [GPLv3 文本](GPL-3.0.txt)。
- 本次新增的 IPC、服务装载与恢复、写集提交、设备授权检查、独立服务入口、故障实验、Windows 运行工具、图文和实测记录见本仓库提交历史。其他参赛项目仅用于理解公开设计与 [方案对照](RESULTS.md)，未将其代码、日志或视频作为本项目成果。
- 构建使用 Zig、Python、Perl 与 QEMU。视频使用本地语音合成和 FFmpeg。仓库不分发上述工具的安装包、模型权重或来自设备的个人资料。
