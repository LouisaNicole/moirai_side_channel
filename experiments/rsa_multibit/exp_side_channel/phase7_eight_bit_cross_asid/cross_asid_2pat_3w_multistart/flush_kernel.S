.text
.globl chase_page
.type chase_page,@function
chase_page:
 xorq %rax,%rax
.globl benchmark_begin
benchmark_begin:
 nop
.globl chase_load_00
chase_load_00:
 movq 0(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_01
chase_load_01:
 movq 448(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_02
chase_load_02:
 movq 128(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_03
chase_load_03:
 movq 704(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_04
chase_load_04:
 movq 256(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_05
chase_load_05:
 movq 960(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_06
chase_load_06:
 movq 384(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_07
chase_load_07:
 movq 832(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_08
chase_load_08:
 movq 64(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_09
chase_load_09:
 movq 640(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_10
chase_load_10:
 movq 192(%rdi,%rax,8),%rax
 andq $1,%rax
.globl chase_load_11
chase_load_11:
 movq 896(%rdi,%rax,8),%rax
 andq $1,%rax
.globl benchmark_end
benchmark_end:
 nop
 ret
.size chase_page,.-chase_page
.section .note.GNU-stack,"",@progbits
