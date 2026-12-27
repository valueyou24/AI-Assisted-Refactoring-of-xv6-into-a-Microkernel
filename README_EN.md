<div align="center">
  <a href="https://www.scuec.edu.cn/xxkg/xxbs.htm"><img src="docs/readme/scuec.png" width="318" alt="South-Central Minzu University"></a>
  <h1>Proj7-Deep</h1>
  <p><strong>AI-Assisted Refactoring of xv6 into a Microkernel</strong><br>
    South-Central Minzu University &nbsp;·&nbsp; DeepSystem</p>
  <p>
    <a href="evidence/README.md"><img src="docs/readme/validation.png" width="466" alt="CPU: RISC-V / LoongArch · FS: xv6 / ext2 / FAT32 · QEMU: 36 / 36 passed"></a>
  </p>
  <p><a href="docs/DeepSystem-Report.pdf">Report</a> &nbsp;·&nbsp; <a href="docs/DeepSystem-Progress.pptx">Slides (PPTX)</a> &nbsp;·&nbsp; <a href="docs/DeepSystem-Progress.pdf">Slides (PDF)</a> &nbsp;·&nbsp; <a href="demo/Proj7-Deep.mp4">Video (MP4)</a> &nbsp;·&nbsp; <a href="https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp">Baidu Netdisk</a> &nbsp;·&nbsp; <a href="docs/RUN.md">Quick start</a> &nbsp;·&nbsp; <a href="docs/README.md">Docs</a></p>
  <p><a href="README.md">简体中文</a> &nbsp; / &nbsp; <strong>English</strong></p>
</div>

---

**If the file service crashes after creating a file in memory but before replying, can an application keep using its open descriptors?** In our fault-injection test, the uncommitted file disappeared. The reader on an existing file continued at the second byte and read `BCCC`. The application kept both descriptors open throughout the test, and the virtual machine stayed up.

Proj7-Deep moves file system operations, block request construction and terminal line editing into three separate user processes. The kernel passes requests through synchronous IPC, saves the last acknowledged state and cancels the current request if a service faults or times out. **RISC-V and LoongArch each passed 18 groups of QEMU tests, for 36 groups in total.**

| Project | Details |
| --- | --- |
| Competition | 2026 National Collegiate Computer Systems Competition · OS Design · Central, Western and Southern China Regional · Functional Challenge |
| Challenge | **proj7** · AI-Assisted Refactoring of xv6 into a Microkernel |
| Repository | [GitHub](https://github.com/valueyou24/AI-Assisted-Refactoring-of-xv6-into-a-Microkernel) · `main` &nbsp; / &nbsp; [Competition archive](https://gitlab.eduxiji.net/T2026105249913939/project3328599-430001) · `master` |
| Team | South-Central Minzu University · [DeepSystem roles and milestones](docs/PROGRESS.md) |
| Implementation | C and architecture-specific assembly · QEMU RISC-V 64 and LoongArch 64 · xv6, ext2 and FAT32 |
| Demo (12:04) | 01:04 privilege boundaries · 06:08 fault before commit · 08:27 three-core tests · 10:48 benchmark comparison |

### Demo video

[**Open the local MP4**](demo/Proj7-Deep.mp4) · [Baidu Netdisk](https://pan.baidu.com/s/1fA0GS5V7tbJeK7zr94Rusg?pwd=8gkp) (code `8gkp`) · [Chapters](demo/chapters.txt) · [Chinese subtitles](demo/DeepSystem.srt)

For offline playback, open `demo/Proj7-Deep.mp4` in a player that supports HEVC. The original 1080p video (134 MiB) is stored with [Git LFS](https://git-lfs.com/). If you received a small text file, run `git lfs pull` in the cloned repository or download the video from Baidu Netdisk.

The video combines actual QEMU serial logs, source excerpts and architecture diagrams with Mandarin narration. The report, slides and supporting guides are in Chinese. To run the demonstration live, use the commands in section 5 or follow the [walkthrough](docs/DEMO.md).

[Check the six requirements](docs/REVIEW.md) · [Inspect the fault checks](src/user/deepcheck.c#L40-L57) · [Browse the test logs](evidence/README.md)

## 1. How a file read crosses the privilege boundary

![A read in HandsoMeOS and Proj7-Deep. Path lookup, caching and block request construction move to user space. The kernel controls device access.](docs/readme/boundary-en.png)

**Figure 1. What moved into user space?** The dashed line separates user space above from the kernel below. The same `cat` program still calls `open` and `read`. The kernel now hands the path to `volume`. On a cache miss, `volume` requests a block from `drive` through the kernel. Once `drive` computes the sector and prepares the descriptors, the kernel checks the direction and range before allowing the transfer.

### How the three services work together

![Applications reach volume, drive and line through kernel ports. The kernel mediates access to VirtIO and the serial port.](docs/readme/architecture-en.png)

**Figure 2. File and terminal requests.** Arrows show requests and replies. All messages between processes pass through kernel ports. The kernel embeds the three service ELF files as read-only data and loads each into a separate address space at boot. This lets the file service start before the root file system is available.

| Service | User-space responsibilities | Kernel responsibilities | How to verify |
| --- | --- | --- | --- |
| [volume](src/service/volume.c) | Paths, mounts, inodes, three file systems, cache and pending writes | File descriptors, shared offsets and checkpoints at reply time | [Cross-device copy](evidence/riscv/public_vfs.txt) · [Read after remount](evidence/loongarch/remount_io.txt) |
| [drive](src/service/drive.c) | Partition offsets, sector numbers, VirtIO headers and descriptor chains | [Authorization](src/kernel/virtio_disk.c), DMA, registers and interrupts | Without an authorized sector, the kernel must reject even a well-formed read request. |
| [line](src/service/line.c) | Editing, echo, backspace, EOF and line buffering | UART, raw byte queue and interrupts | [Shell commands after recovery](evidence/loongarch/recover.txt) |

Each [port](src/kernel/port.c) serves callers in ticket order and handles one request at a time. A [message](src/kernel/port.h) has a 288-byte header and up to 4096 bytes of payload. The file service identifies open objects by number. Applications cannot dereference pointers into the service's memory.

Compare the [ELF audit](evidence/audit.txt) with the [serial log](evidence/riscv/recover.txt). The audit checks kernel symbols, segment permissions and the bytes embedded in the kernel. The log shows three distinct service PIDs at startup, during faults and after recovery. The [design guide](docs/DESIGN.md) explains the loader.

## 2. Checking file offsets after recovery

![A fault before the reply cancels one request. The kernel restores acknowledged state, and the caller reuses the existing handle.](docs/readme/recovery-en.png)

**Figure 3. When writes take effect.** In the orange region, `volume` has updated its in-memory state but has yet to submit the write set to the device. The kernel can discard those changes and restore the last checkpoint. The green arrows follow a subsequent request through the original handle, device write and checkpoint update.

[deepcheck.c](src/user/deepcheck.c) opens the same file twice to give the reader and writer independent offsets.

| Stage | Action | Expected result |
| --- | --- | --- |
| Set up | Write `AB` and use the second descriptor to read `A`. | The read offset is 1 and the write offset is 2. |
| Fault before commit | Have `volume` create `.rollback` and prepare a write set, then raise an exception before the reply. | The call fails and `.rollback` is absent after recovery. |
| Reuse the descriptors | Trigger faults in `volume`, `drive` and `line` in sequence. Append `C` through the original writer after each restart. | The file contains `ABCCC`. The original reader reads `BCCC` from offset 1. |
| Test timeout and authorization | Make `drive` spin until the timer cancels the request, then probe it again. | The driver responds again and the kernel still rejects unauthorized reads. |

The program checks `BCCC` byte by byte. It prints `DEEPCHECK PASS` only after all assertions pass. Over three rounds on three cores, each architecture recorded **3 restarts of volume, 6 of drive and 3 of line**. The extra timeout accounts for the second driver restart in each round. Both guests could still read `EXT2_LIVE` and `FAT_LIVE`.

[Full RISC-V trace](evidence/riscv/recover.txt) · [Full LoongArch trace](evidence/loongarch/recover.txt)

**Recovery limits.** The checkpoint covers one request before commit. It cannot undo earlier committed chunks or writes that have already reached the device. A reboot loses processes and in-memory checkpoints. We tested xv6 log replay separately and added no power-loss journal to ext2 or FAT32.

![Cumulative service restarts over three rounds on RISC-V and LoongArch. Each guest records 12 restarts.](docs/readme/rounds-en.png)

**Reading the counters.** One curve tracks `drive`. The other shows the identical counts for `volume` and `line`. Each of the 12 resets on each architecture matches one cancelled request. The [code walkthrough](docs/CODE.md) traces the bytes and offsets through each fault.

[Where a write can still be discarded](docs/figures/commit-window-en.png). A 4 KiB write spans two requests. If the first 3 KiB succeeds and the second request fails, the file offset can advance even though the call returns −1. This follows from [the write loop](src/kernel/file.c#L137-L154). We did not inject this particular failure.

## 3. Regression coverage

| Test group | RISC-V | LoongArch | Checks |
| --- | --- | --- | --- |
| Single-core rev5 | [63/63](evidence/riscv/quick.txt) · [69/69](evidence/riscv/full.txt) | [63/63](evidence/loongarch/quick.txt) · [69/69](evidence/loongarch/full.txt) | Quick and full suites, including completion markers |
| Three-core rev5 | [63/63](evidence/riscv/quick3.txt) · [69/69](evidence/riscv/full3.txt) | [63/63](evidence/loongarch/quick3.txt) · [69/69](evidence/loongarch/full3.txt) | Both suites under concurrent scheduling |
| Beihang extensions | [10/10](evidence/riscv/summary.txt) | [10/10](evidence/loongarch/summary.txt) | VFS, error handling, mounts, persistence and three-core I/O |
| Service recovery | [3 rounds](evidence/riscv/recover.txt) | [3 rounds](evidence/loongarch/recover.txt) | Three faults and one timeout per round, with checks on open descriptors and mounted data |
| Forced shutdown | [3/3](evidence/riscv/logstress.txt) | [3/3](evidence/loongarch/logstress.txt) | Orphan reclamation in `forphan` and `dorphan`, log replay in `logstress` |

Each architecture ran four rev5 groups, ten extension groups, one repeated recovery group and three forced shutdown groups. The full suite includes the quick suite, and Beihang's `test_baseline` overlaps with the quick suite. The [36 logs](evidence/README.md) count executions of test groups. Individual test cases can appear more than once.

We used Windows, Zig 0.14.1 and QEMU 11.1.4. The guest ran the original test programs with an adapted Python harness on the host. These results cover local testing. We did not run the complete official GNU/Linux evaluation pipeline.

## 4. Performance and design trade-offs

![Median command times for six combinations. Five improved. The LoongArch xv6 root file system took 8.6% longer.](docs/readme/benchmark-en.png)

**Figure 4. End-to-end command time.** Blue bars show the Beihang baseline and green bars show Proj7-Deep. The axis starts at zero. Shorter bars mean less time. We alternated builds, ran `vfsbench PATH 2 64` five times per build and configuration, and took the median. Timing starts when the host sends the command and ends at the next shell prompt. It includes program loading, file operations and serial output.

- **FAT32 showed the largest reductions.** Time fell from 1789.50 to 983.84 ms on RISC-V and from 1709.51 to 953.96 ms on LoongArch. The corresponding reductions for ext2 were 26.4% and 22.5%.
- **The xv6 root file system behaved differently on the two architectures.** Time fell by 11.7% on RISC-V. On LoongArch it rose from 1582.55 to 1719.31 ms, an **8.6% increase**. Both rounds showed the slowdown.
- **The cause needs further measurement.** ext2 and FAT32 can combine repeated writes to a block within one request. xv6 preserves journal write order. IPC, scheduling and checkpoint copies also take time. This experiment cannot separate those costs or predict throughput on physical hardware.

At 10:48 the video shows the [first round](evidence/timings.csv), when other QEMU tasks were active. Figure 4 uses the [isolated rerun](evidence/timings-serial.csv). The [results guide](docs/RESULTS.md) reports both rounds separately and explains how to rebuild the baseline and recalculate the medians.

[Inspect all five measurements per build and configuration](docs/readme/samples-en.png). Pairing by architecture, file system and trial gives 30 pairs in the isolated rerun. Proj7-Deep completed 25 faster. All five slower pairs came from the LoongArch root file system. Five trials per configuration give limited evidence about other workloads.

### How much code moved?

![Physical lines in the kernel, services and other src files before and after refactoring](docs/figures/source-balance-en.png)

Seven files moved from the kernel to the services directory, four unchanged. The kernel directory lost 4,191 lines while the full `src` tree grew by 587 (+3.1%). These counts include comments, blank lines and build files. [Counting method and reproducible comparison](docs/REVIEW.md)

### Comparison with related designs

Proj7-Deep checks the file offset, staged writes and recovery checkpoint at the same request boundary. Only persistent service state enters the `volume` checkpoint. On restart the service rebuilds the cache and discards pending writes. Each checkpoint copies 11,128 bytes on RISC-V and 11,152 bytes on LoongArch, about 5.2% of each writable segment. The kernel still reserves 32 KiB per port.

Some related projects use a separate supervisor in user space. Our kernel manages recovery for three fixed services, saving one resident process at the cost of tighter coupling between policy and kernel. A single consumer per port also limits concurrency. We compared other teams' published designs and benchmarked only the locally rebuilt Beihang baseline. [Sources and code changes](docs/RESULTS.md)

## 5. Reproducing the results

**Verify archived results.** Run the following command at the repository root. It uses only the Python standard library to check the logs and counters and recalculate both rounds of benchmarks without starting QEMU.

```sh
python tools/check_evidence.py
```

**Run the live demo on both architectures.** Follow the [setup guide](docs/RUN.md) to install Python, Zig 0.14.1, Perl and both QEMU emulators. In Windows PowerShell, run the following commands.

```powershell
.\Run-Deep.ps1 -Arch riscv -Action build
.\Run-Deep.ps1 -Arch riscv -Action demo
.\Run-Deep.ps1 -Arch loongarch -Action build
.\Run-Deep.ps1 -Arch loongarch -Action demo
```

Each demo boots a three-core guest on a temporary copy of the disk, mounts both partitions, writes markers and runs one round of fault injection. Look for these lines near the end of the serial output.

```text
DEEPCHECK PASS rollback + offset + 3 faults + timeout
$ cat /mnt/check
before
$ cat /fat/check
stable
$ echo SHELL_ALIVE
SHELL_ALIVE
```

The demo build enables limited fault injection by default. The [run guide](docs/RUN.md) covers disabling it, full regression runs, three-core tests and power cuts. The [plotting script](tools/readme_figures.py) regenerates the Chinese SVGs for figures 1 and 4 and exports Chinese figures 1–4 with `--png`. The English vector sources are [privilege boundaries](docs/readme/boundary-en.svg), [architecture](docs/readme/architecture-en.svg), [recovery](docs/readme/recovery-en.svg), [command time](docs/readme/benchmark-en.svg), [restart counts](docs/readme/rounds-en.svg) and [individual measurements](docs/readme/samples-en.svg).

## 6. Code and documentation

He Hang (何航, team lead) designed the architecture and optimized the code. Zhang Yaning (张亚宁) reviewed the code and reproduced the results. Chen Pei (陈佩) reviewed the documentation. The project builds on MIT xv6-riscv rev5 and Beihang HandsoMeOS and preserves attribution and licenses for upstream file systems, architecture ports and tests.

| Topic | Resources |
| --- | --- |
| Design and results | [Implementation](docs/DESIGN.md) · [Code walkthrough](docs/CODE.md) · [Performance and related designs](docs/RESULTS.md) |
| Kernel and services | [Kernel](src/kernel/) · [Service processes](src/service/) · [User programs](src/user/) |
| Tests and experiments | [Beihang test harness](tests/) · [Build and verification tools](tools/) · [Run logs](evidence/README.md) |
| Development | [Problems and solutions](docs/DEVLOG.md) · [AI tools, tasks and verification](docs/AI.md) |
| Versions and licenses | [Beihang HandsoMeOS](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748) `41290d3` · [Attribution](docs/compliance.md) · [BSD-2-Clause](LICENSE) · [MIT](src/LICENSE) |

Commit `dfe18a2` imports the upstream code. The tests used the runtime in `dd0873d`. Later commits add documentation, figures, evidence and demo materials. Keep the full Git history to rebuild the Beihang baseline.

The university emblem and bilingual wordmark come from [South-Central Minzu University's visual identity page](https://www.scuec.edu.cn/xxkg/xxbs.htm).

[简体中文](README.md) · **English**
