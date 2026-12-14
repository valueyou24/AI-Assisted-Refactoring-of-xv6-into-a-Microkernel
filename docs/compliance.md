# 来源与许可证

[项目首页](../README.md) · [开发记录](DEVLOG.md)

- 起点为赛题指定的 [HandsoMeOS 北航扩展版](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748/-/tree/41290d31543e3e092c146d0bfd266f3ea16b30ce)。本仓库首次提交 `dfe18a2` 留存导入内容，保留 [BSD-2-Clause 声明](../LICENSE) 和 [MIT 声明](../src/LICENSE)。原始教学系统来自 [MIT xv6-riscv rev5](https://github.com/mit-pdos/xv6-riscv/releases/tag/xv6-riscv-rev5)。
- 北航提供了 HAL、VFS、ext2、FAT32、LoongArch 移植、镜像工具和测试框架。根据其 [来源说明](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748/-/blob/41290d31543e3e092c146d0bfd266f3ea16b30ce/docs/contest/compliance.md)，LoongArch 部分参考 xv6-loongarch-exp。原有 fs、log、bio、block、vfs、ext2、fat32 等文件迁到 [服务目录](../src/service/) 并按服务运行环境调整，原模块归属不变。
- `src/tests/cmds.sh`、`src/tests/hello.c`、`src/user/test1.c`、`src/user/test2.c` 沿用北航引入的 [xv6-extend-vfs 测例](https://github.com/yanjun-wen/xv6-extend-vfs/tree/21a6ac6805e3f7309da5576423eb4feb0efc8566/tests)。版本与上游已做的注释、行尾处理见 [版本记录](../tests/VFS_TESTS_PIN.txt)。对应许可见 [GPLv3 文本](GPL-3.0.txt)。
- 本次新增的 IPC、服务装载与恢复、写集提交、设备授权检查、独立服务入口、故障实验、Windows 运行工具、图文和实测记录见本仓库提交历史。其他参赛项目仅用于理解公开设计与 [方案对照](RESULTS.md)，未将其代码、日志或视频作为本项目成果。
- 构建使用 Zig、Python、Perl 与 QEMU。视频使用本地语音合成和 FFmpeg。仓库不分发上述工具的安装包、模型权重或来自设备的个人资料。
