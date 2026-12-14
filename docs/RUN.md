# 构建、复测与故障定位

[首页](../README.md) · [架构](DESIGN.md) · [测试证据](RESULTS.md)

## 本机最快入口

在项目根目录启动 PowerShell。首次检出或改过源文件后先执行 build。demo、shell、test 在没有镜像时自动构建，已有镜像时直接使用。demo 使用临时磁盘副本，结束后自动关闭模拟器。

```powershell
.\Run-Deep.ps1 -Arch riscv -Action build
.\Run-Deep.ps1 -Arch riscv -Action demo
.\Run-Deep.ps1 -Arch loongarch -Action build
.\Run-Deep.ps1 -Arch loongarch -Action demo
```

在原开发目录，启动脚本会临时把同级 `.build` 内的工具加入当前进程 PATH。脚本退出时还原环境。仓库没有携带模拟器、令牌、报名表或预构建系统镜像。独立检出时按下一节安装工具。

交互实验使用 `-Action shell`。输入一行命令后按 Enter。Ctrl-C 或输入流结束会退出包装程序。这里看到的 `$` 是来宾的提示符。请在一块干净的演示盘上运行故障注入，测试使用相对路径 `keep.deep` 与 `.rollback`。

## 从干净检出开始

实测环境为 Windows x64、Python 3.14、Zig 0.14.1、Git for Windows 自带 Perl、MSYS2 UCRT64 QEMU 11.1.4。代码以 C 为主，保留架构相关汇编。Python 负责交叉构建、生成宿主机测试镜像与采集证据。没有 WSL 或 Docker 依赖。

1. 准备 Python 3.10 以上、Git、Perl、Zig 0.14.1 和同时提供 `qemu-system-riscv64`、`qemu-system-loongarch64` 的 QEMU。Windows 可在 MSYS2 UCRT64 终端执行 `pacman -S --needed mingw-w64-ucrt-x86_64-qemu mingw-w64-ucrt-x86_64-sdl3`，再将其 bin 目录加入当前终端 PATH。使用系统包管理器时应保留传递依赖。
2. 选择 [Zig 0.14.1](https://ziglang.org/download/) 对应平台的包，将 zig 可执行文件加入 PATH。Windows 若已安装 Git for Windows，启动脚本会尝试定位 Git 目录下的 Perl。`python -m pip install pyelftools` 仅用于审计。
3. 用以下命令检查环境并运行。请在仓库根目录操作。若需要做基线比较，应保留完整 Git 历史。

```sh
zig version
perl -v
qemu-system-riscv64 --version
qemu-system-loongarch64 --version
python tools/build.py riscv
python tools/build.py loongarch
python tools/audit.py
python tools/guest.py --cpus 3 riscv "deepcheck run"
python tools/guest.py loongarch "deepcheck run"
```

`build.py` 把两端产物分别放入 `build/riscv` 和 `build/loongarch`。Zig 的 Clang 前端编译 freestanding 代码，LLD 链接，宿主机版 mkfs 写出 xv6 根盘。`disk.py` 构造单块组、1 KiB 块、128 字节 inode 的 ext2 测试分区。`hostbig.bin` 以 1 MiB 稀疏全零文件实现。FAT32 使用上游 mkfat32 和长文件名样例。最终把三部分拼接成一块原始磁盘。构建时会重新生成镜像，自己要保留的数据应存放在另一份副本。

`guest.py` 使用本机回环连接处理串口，禁用虚拟网卡与图形输出。RISC-V 使用 128 MiB、`-bios none`、非 legacy MMIO。LoongArch 使用 1 GiB、`virtio-blk-pci,disable-legacy=on,vectors=0`。具体启动参数见 [Guest.__enter__](../tools/guest.py)。测试盘由工具自行复制并在结束时清理，`persist` 和断电测试在一次测试的两个会话之间复用同一副本。

## 回归顺序

```sh
python tools/verify.py riscv
python tools/verify.py loongarch
python tools/three.py riscv
python tools/three.py loongarch
python tools/crash.py riscv
python tools/crash.py loongarch
```

| 命令 | 工作量与判定 |
| --- | --- |
| `verify.py ARCH recover` | 三核连续三轮注入，随后读回两个挂载点。出现 `DEEPCHECK FAIL` 即失败 |
| `verify.py ARCH public_vfs error semantics` | 可指定任意测试子集。沿用上游 cmds 和 run.sh 中的 expect、reject、expect-count 规则 |
| `verify.py ARCH` | 10 组扩展场景、recover、quick、full。默认 1 核，smp、mount_storm、recover 使用 3 核 |
| `three.py ARCH` | 在 3 核重跑快速和完整 usertests |
| `crash.py ARCH` | forphan、dorphan 和 logstress，后者最多 5 次捕获日志窗口 |
| `audit.py` | 两架构的机器类型、内核符号、服务段权限、内嵌 ELF 字节一致性 |

每组串口输出位于 `build/ARCH/results/`。重新执行同名测试会写入新的本地日志，仓库的 [归档证据](../evidence/) 保持不变。整组测试耗时与宿主机负载、模拟器版本和存储速度有关。

## GNU 工具链入口

保留上游的 Linux 构建和测试编排。需 GNU Make、Bash、Perl、Python 3、主机 GCC、bc、e2fsprogs、QEMU 与对应架构的 GCC/binutils。按所用发行版设置 `TOOLPREFIX`。本次归档证据来自上面的 Windows/Zig 路线，未在本机另跑 GNU 全矩阵。

```sh
make -C src ARCH=riscv clean
make -C src ARCH=riscv CPUS=3 qemu
make -C src ARCH=loongarch clean
make -C src ARCH=loongarch CPUS=3 qemu
make public_vfs && make run
make loongarch_fat32 && make run
```

GNU Make 两架构共用 src 下的目标文件，请顺序构建并在切换时先 clean。直接运行 make qemu 会使用 src/fs.img，磁盘状态可以跨启动保留。

## 常见问题

- 若 QEMU 在 Windows 启动即显示 Error，先用 `--version` 排除运行库问题。此次环境的 SDL2 兼容层还需要 SDL3，即便使用无图形模式也需要安装。
- 若出现 `panic: exec`，应核对用户程序的可装载段是否按 4096 字节对齐，并检查 mkfs 是否用二进制模式打开文件。LoongArch 完全没有输出时，还应检查入口地址、异常向量的可执行节和直接映射窗口。
- 若修改了服务但输出没有变化，重新 build 并执行审计。构建脚本会按三个 ELF 的内容摘要命名汇编单元，并在链接后核对内嵌文件。
- `usertrap` 在无效地址测试和故障注入中会出现。先对照 PID 与触发命令，再检查最终判定。普通回归中出现 `[port] restored`、`panic:`、缺失成功标志或超时都应调查。
- 关闭注入可以在构建前设置环境变量 `EXTRA_CFLAGS=-DDEEP_NO_INJECT`，然后重建。此时保留只读统计和探测，`deepcheck run` 与 recover 不再适用。演示默认开启注入。
