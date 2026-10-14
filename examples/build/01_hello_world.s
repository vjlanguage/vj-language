	.build_version macos, 15, 0
	.section	__TEXT,__text,regular,pure_instructions
	.globl	_main
	.p2align	4
_main:
	.cfi_startproc
	leaq	L_str(%rip), %rax
	movq	%rax, -8(%rsp)
	retq
	.cfi_endproc

	.section	__TEXT,__cstring,cstring_literals
L_str:
	.asciz	"Developer"

L_str.1:
	.asciz	"Welcome, "

L_str.2:
	.asciz	"!"

.subsections_via_symbols
