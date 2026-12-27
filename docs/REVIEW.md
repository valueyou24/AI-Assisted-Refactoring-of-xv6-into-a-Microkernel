# 从赛题要求到运行证据

[项目首页](../README.md) · [技术索引](README.md) · [实验报告](RESULTS.md) · [从构建开始复现](RUN.md)

**最短核验路径**　先看 [deepcheck 第 40–57 行](../src/user/deepcheck.c#L40-L57)定义的失败条件，再看 [RISC-V 第三轮](../evidence/riscv/recover.txt#L77-L84) 和 [LoongArch 第三轮](../evidence/loongarch/recover.txt#L75-L82)。两个平台最后都打印 `DEEPCHECK PASS`。其中 `BCCC` 是程序内部比较的四个字节，串口只打印整轮是否通过。

## 1. 六项要求怎样核对

| 赛题任务 | 实现或材料 | 可以核验的结果 | 证据范围 |
| --- | --- | --- | --- |
| 用户态服务与 IPC | [装载与端口](../src/kernel/port.c) · [volume](../src/service/volume.c) · [drive](../src/service/drive.c) · [line](../src/service/line.c) | [ELF 审计](../evidence/audit.txt)检查段权限、内核符号和嵌入字节。[启动记录](../evidence/riscv/recover.txt#L1-L9)给出三个独立 PID | 设备寄存器、队列发布、DMA 地址和中断仍由内核负责 |
| rev5 和北航回归 | [来宾用例](../src/user/usertests.c) · [宿主断言](../tools/verify.py) | [36 组逐项记录](../evidence/README.md)。每架构单核和三核各跑 quick 63 项、full 69 项。另有 10 个扩展场景 | 快速集合包含于完整集合。北航的 test_baseline 与快速集合重叠。使用 Windows 适配驱动，仅报告本地验证结果 |
| 故障隔离与恢复 | [异常入口](../src/kernel/trap.c#L80-L86) · [原地恢复](../src/kernel/port.c#L211-L242) · [来宾断言](../src/user/deepcheck.c#L33-L59) | 每架构运行 3 轮，每轮三次服务异常、一次忙循环超时。原读写描述符继续可用，未提交文件不可见 | 三轮在一次启动中连续运行，不能换算成独立故障概率 |
| 双架构 | [RISC-V 汇总](../evidence/riscv/summary.txt) · [LoongArch 汇总](../evidence/loongarch/summary.txt) | 两端各 18 组，共用消息协议和服务源码。设备分别通过 MMIO 和 PCI 接入 | QEMU virt，未验证真实板卡 |
| 三种文件系统 | [跨盘复制](../evidence/riscv/public_vfs.txt) · [重挂载](../evidence/loongarch/remount_io.txt) · [断电回放](../evidence/riscv/logstress.txt) | xv6 根盘与 ext2、FAT32 挂载卷均有读写验证。服务重置后还会读回两个挂载卷上的标记 | 强制中断后的日志回放验证针对 xv6。挂载卷读回不能证明任意断电一致性 |
| AI 辅助过程 | [分轮提示、用途与核验](AI.md) · [开发记录](DEVLOG.md) · [团队分工](PROGRESS.md) | 可按轮次追溯设计选择、调试依据和检查步骤 | 提示按任务归纳，实测数字来自归档文件 |

## 2. 一次写入失败，能否重试？

**先定位失败发生在哪一步。** 进程看到的返回值、内核保存的文件偏移和设备已经接收的块属于三个不同层面。下图以一次带有待写块的 volume 请求为例。

![暂存写、逐块下发与回复三个阶段的证据和恢复范围](figures/commit-window.png)

| 时间点 | 发生了什么 | 失败后能下什么结论 |
| --- | --- | --- |
| 写集还在 volume | [DISCARD](../src/service/volume.c#L294-L305) 在 `end_op` 后且 `count > 0` 时触发异常，尚未把这批块交给内核 | **已注入。** 内核恢复旧检查点并取消在途请求。探测确认服务能响应，程序另行检查目录里没有 `.rollback` |
| 内核正在下发 | [flush](../src/kernel/port.c#L184-L200) 先验证整组分区和块号，再逐条调用 drive。某一步出错时返回失败 | **依据源码推断。** 已写出的前缀可能保留。现有实验没有在每个块完成后分别注入失败，调用者不能只凭负返回值就重复非幂等操作 |
| 下发成功，准备唤醒 | [sys_serve](../src/kernel/port.c#L255-L270) 依次执行 `flush`、`snapshot`、`finish`。[stream](../src/kernel/file.c#L140-L155) 按有效正返回值推进偏移 | **有正常路径和故障后读写证据。** 没有在保存检查点后、调用者取走结果前单独注入故障 |
| 整机停止 | [强制关机试验](../tools/crash.py)保留同一磁盘重新启动，内存检查点与打开的 fd 均已消失 | **单独验证。** 检查孤儿回收与 xv6 日志回放，无跨重启保留 fd 的承诺 |

**一个便于答辩的反例。** 假设应用写入 4,096 字节，按当前 [日志预算](../src/kernel/param.h) 和 [分片逻辑](../src/kernel/file.c#L137-L154) 分成 3,072 和 1,024 字节两次请求。若第一段写满，第二段在下发前失败，第一段已使偏移增加 3,072，外层调用仍可返回 −1。此例由控制流推导，未单独进行故障注入。

### 区分三种容易混淆的故障

- **服务在用户态忙循环。** 两端从[用户陷阱入口](../src/kernel/trap.c#L80-L86)和 [LoongArch 对应入口](../src/kernel/arch/loongarch/trap.c#L104-L110)进入 `watch`。BUSY 且距最近进展超过 12 tick 时触发重置。这个阈值不代表端到端恢复耗时。
- **设备完成但中断丢失。** LoongArch 的[定时检查](../src/kernel/arch/loongarch/trap.c#L218-L223)可以发现完成环已有的结果。[transfer 等待循环](../src/kernel/virtio_disk.c#L333-L346)没有给永不返回的设备设置同样的截止时间。
- **服务提出越权读。** [drive 的 PROBE](../src/service/drive.c#L43-L48) 构造形状合法、没有扇区授权的请求。[内核校验](../src/kernel/virtio_disk.c#L301-L332)绑定方向、分区、块号和 DMA 窗口。该负例验证拒绝路径，其他非法组合仍需分别测试。

## 3. 代码减少在哪里？

![按相同比例显示内核、用户态服务和其余文件行数](figures/source-balance.png)

| 物理行统计 | 北航基线 dfe18a2 | 受测代码 dd0873d | 变化 |
| --- | ---: | ---: | ---: |
| src/kernel | 11,793 | 7,602 | −4,191 |
| src/service | 0 | 4,673 | +4,673 |
| src 其余文件 | 7,058 | 7,163 | +105 |
| **src 合计** | **18,851** | **19,438** | **+587** |

内核目录减少 35.5%，整个 src 增加 3.1%。其中 [block.c、ext2.c、log.c、vfs.c](compliance.md) 原样移到服务目录，bio.c、fs.c、fat32.c 迁移时作了适配。这些行数包含空行、注释和构建文件，不能直接表示可信代码量、二进制体积或内存占用。只计 `.c`、`.h`、`.S` 时，内核目录为 11,661 → 7,469 行，整个 src 为 17,960 → 18,507 行。

**为什么当前目录多出 21 行？** 受测提交之后，[来源说明](../src/README.md)新增 13 行，[公共头文件](../src/kernel/types.h)新增 8 行来源注释与空行。可用 `git diff --numstat dd0873d HEAD -- src` 核对，另见[双架构复验](DEVLOG.md)。

在有完整历史的仓库根目录运行下列 Python 代码即可复算。使用 Git 中的文件内容，避免工作区未跟踪文件和本地换行设置影响结果。

```python
import io
import subprocess
import zipfile

for rev in ("dfe18a2", "dd0873d"):
    data = subprocess.check_output(["git", "archive", "--format=zip", rev, "src"])
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        rows = {p: len(archive.read(p).splitlines())
                for p in archive.namelist() if not p.endswith("/")}
    for kind in ("all", "C/H/S"):
        selected = {p: n for p, n in rows.items()
                    if kind == "all" or p.endswith((".c", ".h", ".S"))}
        kernel = sum(n for p, n in selected.items() if p.startswith("src/kernel/"))
        service = sum(n for p, n in selected.items() if p.startswith("src/service/"))
        total = sum(selected.values())
        print(rev, kind, kernel, service, total - kernel - service, total)
```

## 4. 数据怎样复核？

在根目录运行 `python tools/check_evidence.py`，只读现有日志并复算两轮耗时。若要重新运行来宾，按[运行手册](RUN.md)构建后分别执行 `python tools/verify.py riscv recover` 和 `python tools/verify.py loongarch recover`。

[独立复测](../evidence/timings-serial.csv)采用五轮交替顺序。LoongArch 的 xv6 根盘五对都变慢，命令耗时中位数从 1,582.55 ms 增至 1,719.31 ms。该命令包括装载、文件操作及串口交互。要区分 IPC、检查点复制和设备等待各自的代价，还需要分段计时或控制变量实验。参见[两轮数据、样本分布及可比范围](RESULTS.md)。
