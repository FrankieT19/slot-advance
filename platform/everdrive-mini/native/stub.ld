/* Adapted from ValadAmoleo/Amoleo-OS @ b7da734217d193bf255be27dc14034289856478d; GPL-3.0-or-later. */
SECTIONS { .all 0x0200847c : SUBALIGN(4) { *(.text.entry) *(.text*) *(.rodata*) *(.glue*) *(.v4_bx) *(.data*) *(.bss*) } }
