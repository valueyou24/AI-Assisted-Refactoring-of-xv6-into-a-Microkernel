"""Generate the README comparisons. SVG needs only Python. Use --png with resvg-py for previews."""
from pathlib import Path
import csv
import sys
from statistics import median
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
INK, GRAY, NAVY, GREEN, RED = "#132d46", "#48627a", "#315f98", "#00796b", "#b24220"
W = 1500
s = []


def box(x, y, w, h, color, radius=0):
    s.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{radius}" fill="{color}"/>')


def label(x, y, value, size=26, color=INK, bold=False, align="start"):
    s.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" text-anchor="{align}" '
             f'font-weight="{700 if bold else 400}">{escape(str(value))}</text>')


def start(height, title, subtitle):
    s.clear()
    s.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{height}" '
             f'viewBox="0 0 {W} {height}" font-family="Microsoft YaHei, Noto Sans CJK SC, sans-serif">'
             f'<title>{escape(title)}</title><desc>{escape(subtitle)}</desc>')
    box(0, 0, W, height, "#f7fafc")
    label(52, 65, title, 40, INK, True)
    label(53, 111, subtitle, 25, GRAY)
    label(1446, 62, "DeepSystem   /   PROJ7", 23, GREEN, True, "end")


def save(name):
    (DOCS / (name + ".svg")).write_text("\n".join(s + ["</svg>"]) + "\n", encoding="utf8", newline="\n")


def boundary():
    start(736, "同一条读请求，哪些工作移出了内核？", "以 cat /mnt/hello.c 为例，假设缓存未命中。虚线标出用户态与内核态的边界。")
    for i, (title, color) in enumerate([("北航 HandsoMeOS", NAVY), ("Proj7-Deep", GREEN)]):
        x = 52 + 720 * i
        box(x, 150, 676, 495, "#ffffff", 14)
        box(x, 150, 676, 60, color, 10)
        box(x, 190, 676, 20, color)
        label(x + 26, 191, title, 30, "white", True)
        label(x + 648, 191, ["内核内调用", "通过 IPC 通信"][i], 24, "white", False, "end")
        box(x + 23, 235, 630, 58, "#e8eff8", 8)
        label(x + 338, 273, "应用   ·   open / read / close", 26, INK, True, "middle")
        if not i:
            label(x + 338, 360, "用户态只有应用参与这条路径", 25, GRAY, False, "middle")
        else:
            for j, (role, task) in enumerate([("volume", "解析路径、读取文件块"), ("drive", "构造扇区请求和描述符")]):
                a = x + 23 + j * 320
                box(a, 310, 310, 93, "#ddf3ef", 8)
                label(a + 155, 347, role, 27, GREEN, True, "middle")
                label(a + 155, 383, task, 23, INK, False, "middle")
        s.append(f'<path d="M{x+20} 434 h635" stroke="#7090a9" stroke-dasharray="9 7" stroke-width="2"/>')
        box(x + 255, 413, 166, 42, "white")
        label(x + 338, 442, "权限边界", 22, GRAY, True, "middle")
        box(x + 23, 465, 630, 155, "#e8eff8", 8)
        lines = [("内核   ·   路径到设备", "VFS、ext2、缓存和块请求构造", "文件描述符、设备传输、DMA 与中断"),
                 ("内核   ·   通信与设备访问", "端口排队、文件偏移和检查点", "校验请求、设备传输、DMA 与中断")][i]
        for j, line in enumerate(lines):
            label(x + 338, 508 + j * 43, line, 26 if j == 0 else 24, NAVY if j == 0 else INK, j == 0, "middle")
    label(54, 699, "图中只列出读取文件的路径。第三个服务 line 负责终端行编辑与回显，参与 cat 的输出阶段。", 25, GRAY)
    save("boundary")


def benchmark():
    with (ROOT / "evidence/timings-serial.csv").open(encoding="utf-8-sig") as f:
        samples = list(csv.DictReader(f))
    start(863, "六种组合的命令耗时对照", "vfsbench PATH 2 64    /    单核 QEMU    /    每版 5 次取中位数    /    单位为毫秒，越短越好")
    for x, name, c in [(55, "北航基线", NAVY), (270, "Proj7-Deep", GREEN)]:
        box(x, 147, 34, 18, c, 3)
        label(x + 46, 166, name, 24, INK, True)
    label(1445, 166, "相对基线", 24, GRAY, True, "end")
    for v in range(0, 2001, 500):
        x = 375 + v * .41
        box(x, 208, 1, 572, "#d7e1eb")
        label(x, 193, v, 22, GRAY, False, "middle")
    for i, (arch, title) in enumerate([("riscv", "RISC-V"), ("loongarch", "LoongArch")]):
        y = 250 + i * 300
        label(54, y + 9, title, 28, INK, True)
        if i:
            box(54, y - 57, 1392, 2, "#bbcddd")
        for j, fs in enumerate(["xv6", "ext2", "FAT32"]):
            cy = y + j * 92
            label(249, cy + 9, fs, 26, INK, True)
            values = []
            for k, (build, color) in enumerate([("reference", NAVY), ("deep", GREEN)]):
                rows = [r for r in samples if r["arch"] == arch and r["build"] == build]
                if sorted(int(r["trial"]) for r in rows) != [1, 2, 3, 4, 5]:
                    raise ValueError((arch, build))
                ms = median(float(r[fs.lower() + "_ms"]) for r in rows)
                values.append(ms)
                length = round(ms * .41, 2)
                top = cy - 29 + 33 * k
                box(375, top, length, 24, color, 3)
                box(381 + length, top - 1, 104, 26, "#f7fafc")
                label(387 + length, top + 21, f"{ms:.2f}", 23, color, True)
            pct = 100 * (values[1] / values[0] - 1)
            label(1445, cy + 10, f"{pct:+.1f}%".replace("-", "−"), 31, RED if pct > 0 else GREEN, True, "end")
    label(53, 827, "独立复测   /   timings-serial.csv      计时从发送命令到 shell 再次显示提示符，包含程序装载与串口输出。", 24, GRAY)
    save("benchmark")


if __name__ == "__main__":
    boundary()
    benchmark()
    if "--png" in sys.argv:
        import resvg_py
        fonts = [str(p) for p in Path("C:/Windows/Fonts").glob("msyh*.ttc")]
        for name in ["boundary", "benchmark", "recovery", "architecture"]:
            svg = (DOCS / (name + ".svg")).read_text(encoding="utf8")
            png = resvg_py.svg_to_bytes(svg_string=svg, font_files=fonts, skip_system_fonts=bool(fonts))
            (DOCS / (name + ".png")).write_bytes(png)
