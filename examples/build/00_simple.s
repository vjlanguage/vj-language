	.build_version macos, 15, 0
	.section	__TEXT,__text,regular,pure_instructions
	.globl	_main
	.p2align	4
_main:
	.cfi_startproc
	movq	$3, -8(%rsp)
	retq
	.cfi_endproc

.subsections_via_symbols
