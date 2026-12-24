SECTIONS {
  . = DEFINED(SPOTLESS_STUB_BASE) ? SPOTLESS_STUB_BASE : 0x59d000;
  .stub : { KEEP(*(.entry)) *(.text .text.*) *(.rodata .rodata.*) *(.slots) }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
}
