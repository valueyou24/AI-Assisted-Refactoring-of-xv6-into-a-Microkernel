.section .rodata
.balign 8
.global volume_elf, drive_elf, line_elf
volume_elf:
.incbin "service/volume"
.balign 8
drive_elf:
.incbin "service/drive"
.balign 8
line_elf:
.incbin "service/line"
