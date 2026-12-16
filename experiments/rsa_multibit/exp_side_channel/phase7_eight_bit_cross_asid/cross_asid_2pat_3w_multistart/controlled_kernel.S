.text
.globl r10_kernel
.type r10_kernel,@function
r10_kernel:
 pushq %rbx
 pushq %rbp
 pushq %r12
 pushq %r13
 pushq %r14
 pushq %r15
 movq %rdi,%r12
 movq %rsi,%rbp
 movq %rdx,%r14
 movq %rcx,%r15
 # Initial zero offset depends on every argument; all buffers/state are aligned.
 movq %r15,%rax
 andq $1,%rax
 movq %rbp,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %r14,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %rax,%r13
 movq $2,%rbx
.globl r10_s3_begin
r10_s3_begin:
 nop
 movq 128(%r12,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 xorq %r10,%r10
 movq $16,%r11
 xorq %r9,%r9
.Lstep:
 movq %r10,%rax
 andq $3,%rax
 movq $2,%r8
 testq %rax,%rax
 jne .Lnot_minus
 movq $-1,%r8
 jmp .Lhave_delta
.Lnot_minus:
 cmpq $2,%rax
 jne .Lhave_delta
 movq $1,%r8
.Lhave_delta:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
.globl r10_step_load
r10_step_load:
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lstep
 testq %r9,%r9
 jne .Lfinish
.globl r10_s4_begin
r10_s4_begin:
 nop
 # S4 arithmetic addresses and stack accesses wait for the last S3 demand.
 addq %r13,%r15
 addq %r13,%rsp
 testq $2,%r14
 je .L_no_ctx_enter
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 movl $1,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.L_no_ctx_enter:
 testq %rbp,%rbp
 je .Lskip_mul
 # Preserve actual Delta phase and SysV call alignment; real mode1 noise.
 pushq %r10
 movq %r15,%rdi
 call public_conditional_multiply
 popq %r10
 # Public result low bit is zero for the fixed operands; retain real RAW order.
 movq %rax,%r13
.Lskip_mul:
 testq $2,%r14
 je .L_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.L_no_ctx_exit:
.globl r10_s5_begin
r10_s5_begin:
 nop
 testq $1,%r14
 je .Lfinish
 movq $4,%r11
 movq $1,%r9
 jmp .Lstep
.Lfinish:
.globl r10_s5_end
r10_s5_end:
 nop
 # Fresh anonymous public control pages are read-only zero data in this program.
 # Preserve a RAW dependency from the final demand to every subsequent stack read.
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_kernel,.-r10_kernel
.section .note.GNU-stack,"",@progbits

.text
.globl r10_rev_kernel
.type r10_rev_kernel,@function
r10_rev_kernel:
 pushq %rbx
 pushq %rbp
 pushq %r12
 pushq %r13
 pushq %r14
 pushq %r15
 movq %rdi,%r12
 movq %rsi,%rbp
 movq %rdx,%r14
 movq %rcx,%r15
 # Initial zero offset depends on every argument; all buffers/state are aligned.
 movq %r15,%rax
 andq $1,%rax
 movq %rbp,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %r14,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %rax,%r13
 movq $61,%rbx
.globl r10_rev_s3_begin
r10_rev_s3_begin:
 nop
 movq 3904(%r12,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 xorq %r10,%r10
 movq $16,%r11
 xorq %r9,%r9
.Lrev_step:
 movq %r10,%rax
 andq $3,%rax
 movq $-2,%r8
 testq %rax,%rax
 jne .Lrev_not_minus
 movq $1,%r8
 jmp .Lrev_have_delta
.Lrev_not_minus:
 cmpq $2,%rax
 jne .Lrev_have_delta
 movq $-1,%r8
.Lrev_have_delta:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
.globl r10_rev_step_load
r10_rev_step_load:
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lrev_step
 testq %r9,%r9
 jne .Lrev_finish
.globl r10_rev_s4_begin
r10_rev_s4_begin:
 nop
 # S4 arithmetic addresses and stack accesses wait for the last S3 demand.
 addq %r13,%r15
 addq %r13,%rsp
 testq $2,%r14
 je .Lrev_no_ctx_enter
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 movl $1,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lrev_no_ctx_enter:
 testq %rbp,%rbp
 je .Lrev_skip_mul
 # Preserve actual Delta phase and SysV call alignment; real mode1 noise.
 pushq %r10
 movq %r15,%rdi
 call public_conditional_multiply
 popq %r10
 # Public result low bit is zero for the fixed operands; retain real RAW order.
 movq %rax,%r13
.Lrev_skip_mul:
 testq $2,%r14
 je .Lrev_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lrev_no_ctx_exit:
.globl r10_rev_s5_begin
r10_rev_s5_begin:
 nop
 testq $1,%r14
 je .Lrev_finish
 movq $4,%r11
 movq $1,%r9
 jmp .Lrev_step
.Lrev_finish:
.globl r10_rev_s5_end
r10_rev_s5_end:
 nop
 # Fresh anonymous public control pages are read-only zero data in this program.
 # Preserve a RAW dependency from the final demand to every subsequent stack read.
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_rev_kernel,.-r10_rev_kernel
.section .note.GNU-stack,"",@progbits

.text
.globl r10_p2_kernel
.type r10_p2_kernel,@function
r10_p2_kernel:
 pushq %rbx
 pushq %rbp
 pushq %r12
 pushq %r13
 pushq %r14
 pushq %r15
 movq %rdi,%r12
 movq %rsi,%rbp
 movq %rdx,%r14
 movq %rcx,%r15
 movq %r15,%rax
 andq $1,%rax
 movq %rbp,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %r14,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %rax,%r13
 movq $1,%rbx
 movq 64(%r12,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 xorq %r10,%r10
 movq $16,%r11
 xorq %r9,%r9
.Lp2_step:
 movq %r10,%rax
 andq $1,%rax
 movq $3,%r8
 testq %rax,%rax
 je .Lp2_have
 movq $-1,%r8
.Lp2_have:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lp2_step
 testq %r9,%r9
 jne .Lp2_finish
 addq %r13,%r15
 addq %r13,%rsp
 testq $2,%r14
 je .Lp2_no_ctx_enter
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 movl $1,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lp2_no_ctx_enter:
 testq %rbp,%rbp
 je .Lp2_skip_mul
 pushq %r10
 movq %r15,%rdi
 call public_conditional_multiply
 popq %r10
 movq %rax,%r13
.Lp2_skip_mul:
 testq $2,%r14
 je .Lp2_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lp2_no_ctx_exit:
 testq $1,%r14
 je .Lp2_finish
 movq $4,%r11
 movq $1,%r9
 jmp .Lp2_step
.Lp2_finish:
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_p2_kernel,.-r10_p2_kernel

.text
.globl r10_p3_kernel
.type r10_p3_kernel,@function
r10_p3_kernel:
 pushq %rbx
 pushq %rbp
 pushq %r12
 pushq %r13
 pushq %r14
 pushq %r15
 movq %rdi,%r12
 movq %rsi,%rbp
 movq %rdx,%r14
 movq %rcx,%r15
 movq %r15,%rax
 andq $1,%rax
 movq %rbp,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %r14,%rdx
 shrq $2,%rdx
 orq %rdx,%rax
 movq %rax,%r13
 movq $62,%rbx
 movq 3968(%r12,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 xorq %r10,%r10
 movq $16,%r11
 xorq %r9,%r9
.Lp3_step:
 movq %r10,%rax
 andq $1,%rax
 movq $-3,%r8
 testq %rax,%rax
 je .Lp3_have
 movq $1,%r8
.Lp3_have:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lp3_step
 testq %r9,%r9
 jne .Lp3_finish
 addq %r13,%r15
 addq %r13,%rsp
 testq $2,%r14
 je .Lp3_no_ctx_enter
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 movl $1,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lp3_no_ctx_enter:
 testq %rbp,%rbp
 je .Lp3_skip_mul
 pushq %r10
 movq %r15,%rdi
 call public_conditional_multiply
 popq %r10
 movq %rax,%r13
.Lp3_skip_mul:
 testq $2,%r14
 je .Lp3_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lp3_no_ctx_exit:
 testq $1,%r14
 je .Lp3_finish
 movq $4,%r11
 movq $1,%r9
 jmp .Lp3_step
.Lp3_finish:
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_p3_kernel,.-r10_p3_kernel
.section .note.GNU-stack,"",@progbits
