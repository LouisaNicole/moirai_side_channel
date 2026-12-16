.text
.globl r10_gran_fwd
.type r10_gran_fwd,@function
r10_gran_fwd:
 pushq %rbx
 pushq %rbp
 pushq %r12
 pushq %r13
 pushq %r14
 pushq %r15
 movq %rdi,%r12        # ctrl_page
 movq %rsi,%rbp        # load_count (0..64)
 movq %rdx,%r14        # flags: bit0=s5, bit1=cross_asid, bit2=same_page_mode
 movq %rcx,%r15        # victim_base (4KB-aligned)
 movq %r15,%r13
 andq $1,%r13          # dep = 0 (tied to victim_base alignment)
 movq $2,%rbx
.globl r10_gran_fwd_s3_begin
r10_gran_fwd_s3_begin:
 nop
 movq 128(%r12,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 xorq %r10,%r10
 movq $16,%r11
 xorq %r9,%r9
.Lfwd_step:
 movq %r10,%rax
 andq $3,%rax
 movq $2,%r8
 testq %rax,%rax
 jne .Lfwd_not_minus
 movq $-1,%r8
 jmp .Lfwd_have_delta
.Lfwd_not_minus:
 cmpq $2,%rax
 jne .Lfwd_have_delta
 movq $1,%r8
.Lfwd_have_delta:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lfwd_step
 testq %r9,%r9
 jne .Lfwd_finish
.globl r10_gran_fwd_s4_begin
r10_gran_fwd_s4_begin:
 nop
 addq %r13,%r15
 addq %r13,%rsp
 testq $2,%r14
 je .Lfwd_no_ctx_enter
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 movl $1,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lfwd_no_ctx_enter:
 testq %rbp,%rbp
 je .Lfwd_skip_victim
 xorq %rcx,%rcx
 testq $4,%r14
 jne .Lfwd_sp_loop
.Lfwd_cp_loop:
 movq %rcx,%rax
 shlq $12,%rax
 movq %rcx,%rdx
 addq %rdx,%rdx
 andq $63,%rdx
 shlq $6,%rdx
 addq %rdx,%rax
 addq %r15,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %rcx
 cmpq %rbp,%rcx
 jb .Lfwd_cp_loop
 jmp .Lfwd_skip_victim
.Lfwd_sp_loop:
 movq %rcx,%rdx
 cmpq $32,%rdx
 jb .Lfwd_sp_even
 subq $32,%rdx
 shlq $1,%rdx
 incq %rdx
 jmp .Lfwd_sp_load
.Lfwd_sp_even:
 shlq $1,%rdx
.Lfwd_sp_load:
 shlq $6,%rdx
 addq %r15,%rdx
 movq (%rdx,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %rcx
 cmpq %rbp,%rcx
 jb .Lfwd_sp_loop
.Lfwd_skip_victim:
 testq $2,%r14
 je .Lfwd_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lfwd_no_ctx_exit:
 testq $1,%r14
 je .Lfwd_finish
 movq $4,%r11
 movq $1,%r9
 jmp .Lfwd_step
.Lfwd_finish:
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_gran_fwd,.-r10_gran_fwd

.text
.globl r10_gran_rev
.type r10_gran_rev,@function
r10_gran_rev:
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
 movq %r15,%r13
 andq $1,%r13
 movq $61,%rbx
.globl r10_gran_rev_s3_begin
r10_gran_rev_s3_begin:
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
 jne .Lrev_not_plus
 movq $1,%r8
 jmp .Lrev_have_delta
.Lrev_not_plus:
 cmpq $2,%rax
 jne .Lrev_have_delta
 movq $-1,%r8
.Lrev_have_delta:
 addq %r8,%rbx
 movq %rbx,%rax
 shlq $6,%rax
 addq %r12,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %r10
 decq %r11
 jne .Lrev_step
 testq %r9,%r9
 jne .Lrev_finish
.globl r10_gran_rev_s4_begin
r10_gran_rev_s4_begin:
 nop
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
 je .Lrev_skip_victim
 xorq %rcx,%rcx
 testq $4,%r14
 jne .Lrev_sp_loop
.Lrev_cp_loop:
 movq %rcx,%rax
 shlq $12,%rax
 movq %rcx,%rdx
 addq %rdx,%rdx
 andq $63,%rdx
 shlq $6,%rdx
 addq %rdx,%rax
 addq %r15,%rax
 movq (%rax,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %rcx
 cmpq %rbp,%rcx
 jb .Lrev_cp_loop
 jmp .Lrev_skip_victim
.Lrev_sp_loop:
 movq %rcx,%rdx
 cmpq $32,%rdx
 jb .Lrev_sp_even
 subq $32,%rdx
 shlq $1,%rdx
 incq %rdx
 jmp .Lrev_sp_load
.Lrev_sp_even:
 shlq $1,%rdx
.Lrev_sp_load:
 shlq $6,%rdx
 addq %r15,%rdx
 movq (%rdx,%r13,8),%rax
 andq $1,%rax
 movq %rax,%r13
 incq %rcx
 cmpq %rbp,%rcx
 jb .Lrev_sp_loop
.Lrev_skip_victim:
 testq $2,%r14
 je .Lrev_no_ctx_exit
 movl $50,%edi
 xorl %esi,%esi
 xorl %edx,%edx
 xorl %ecx,%ecx
 leaq feedback(%rip),%r8
 call p23_checkpoint
.Lrev_no_ctx_exit:
 testq $1,%r14
 je .Lrev_finish
 movq $4,%r11
 movq $1,%r9
 jmp .Lrev_step
.Lrev_finish:
 addq %r13,%rsp
 movq %rbx,%rax
 popq %r15
 popq %r14
 popq %r13
 popq %r12
 popq %rbp
 popq %rbx
 ret
.size r10_gran_rev,.-r10_gran_rev
.section .note.GNU-stack,"",@progbits
