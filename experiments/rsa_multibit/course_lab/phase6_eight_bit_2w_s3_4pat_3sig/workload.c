#include "workloads/arithmetic_original.inc"
#include "protocol.h"
#include "workloads/arithmetic_prefix.inc"
#include "calibration_plan.h"
#include "workloads/public_oracle.h"
#include "workloads/eight_oracle.h"
static P23State feedback;
static unsigned terminal_position=1;

static volatile unsigned public_mode;
static volatile unsigned square_completed,multiply_completed;
static volatile unsigned negative_control_diagnostic;
static volatile unsigned prefix_completed,calib1_completed;

static volatile uint64_t sink;
static volatile uint64_t recorded_filter_mask;
static rsa_state *arith;
__attribute__((naked,noinline)) void p23_checkpoint(uint64_t k,uint64_t p,uint64_t e,uint64_t t,P23State *s){__asm__ volatile("nop; ret");}
__attribute__((noinline)) uint64_t public_sample(volatile uint64_t *p){return *p;}
static void cp(unsigned kind,unsigned tag){p23_checkpoint(kind,1,1,tag,&feedback);}
static inline uint64_t demand(const volatile uint64_t *p,uint64_t dep){return p[dep]&1ULL;}
static __attribute__((noinline)) int periodic(const volatile uint64_t *p,int block,unsigned phase,unsigned n){
 uint64_t dep=0;
 for(unsigned k=0;k<n;k++){unsigned m=(phase+k)&3U;block+=(m==0U?-1:m==2U?1:2);dep=demand(p+(size_t)block*8,dep);}
 sink=dep;return block;
}
static __attribute__((noinline)) int history(const volatile uint64_t *p){sink=demand(p+2*8,0);return periodic(p,2,0,16);}
static __attribute__((noinline)) void offpage(const volatile uint64_t *p){
 uint64_t dep=0;for(unsigned i=0;i<32;i++)dep=demand(p+((i*3U)&4095U)*8,dep);sink=dep;
}
static __attribute__((noinline)) void alu_wait(void){__asm__ volatile(".rept 512\n add $1, %%rax\n .endr":::"rax","cc","memory");}
static __attribute__((noinline)) void calibration_wait(void){__asm__ volatile(".rept 2048\n add $1, %%rax\n .endr":::"rax","cc","memory");}
/* Pad .text so public_square lands at exact 2W_S3 / 4Pat address 0x404a00 */
static __attribute__((naked,noinline,used)) void pad_to_public_square(void){__asm__ volatile(".space 0x740, 0x90");}
/* Square is complete; conditional wrapper intentionally executes a real arithmetic prefix. */
__attribute__((noinline)) void public_square(rsa_state *s){mod_mul(s,s->rin,s->rin,s->square);}
__attribute__((noinline)) uint64_t public_conditional_multiply(rsa_state *s){mod_mul_prefix(s,s->result,s->base,s->result);return s->result[0]&1ULL;}
static void initialize_public(rsa_state *s){
 for(unsigned i=0;i<LIMBS;i++){s->n[i]=modulus[i];s->base[i]=base_value[i];s->rin[i]=rin_value[i];s->square[i]=s->result[i]=s->acc[i]=s->term[i]=s->tmp[i]=0;}
}
static int result_equal(const uint64_t *a,const volatile uint64_t *b){uint64_t diff=0;for(unsigned i=0;i<LIMBS;i++)diff|=a[i]^b[i];return diff==0;}
extern uint64_t r10_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
static __attribute__((noinline,noclone)) int controlled_path(const volatile uint64_t *page,unsigned condition,unsigned continue_s5,unsigned tag){
 cp(P23_S3,tag); /* Passive state record, no predicate or workload read. */
 uint64_t last=r10_kernel(page,condition,continue_s5,arith);
 if(condition==1 && tag==0)prefix_completed=1;
 if((tag>>8)==6)calib1_completed++;
 cp(P23_S6,tag);
 return (int)last;
}
__attribute__((noinline)) void resume_multiply(rsa_state *s){
 for(unsigned bit=1;bit<LIMBS*64;bit++){
  if((s->base[bit>>6]>>(bit&63))&1){mod_add(s,s->acc,s->term,s->tmp);for(unsigned i=0;i<LIMBS;i++)s->acc[i]=s->tmp[i];}
  mod_add(s,s->term,s->term,s->tmp);for(unsigned i=0;i<LIMBS;i++)s->term[i]=s->tmp[i];
 }
 for(unsigned i=0;i<LIMBS;i++)s->result[i]=s->acc[i];
}

static volatile uint64_t *calib_arena,*flush_arena;
static unsigned flush_count;
extern uint64_t r10_rev_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t r10_p2_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t r10_p3_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t chase_page(const volatile uint64_t*);
static void mark(unsigned kind,unsigned pos,unsigned epoch,unsigned tag){p23_checkpoint(kind,pos,epoch,tag,&feedback);}
static inline unsigned reverse10(unsigned v){unsigned r=0;for(unsigned j=0;j<10;j++){r=(r<<1)|(v&1);v>>=1;}return r;}
static __attribute__((noinline,noclone)) void fixed_flush(unsigned gpos,unsigned reason){
 unsigned id=++flush_count;
 const volatile uint64_t *arena=flush_arena+(uint64_t)(id-1)*1024*512;
 uint64_t dep=0;
 mark(40,gpos,0,(id<<8)|reason);
 for(unsigned i=0;i<128;i++){
  unsigned page=reverse10(i)^0x155U;
  dep=chase_page(arena+(uint64_t)page*512+(dep&1));
  if((i&63U)==63U)p23_checkpoint(P23_WARM,gpos,0,(id<<16)|((i+1)/64),&feedback);
 }
 sink=dep;mark(41,gpos,0,(id<<8)|reason);
}
static __attribute__((noinline,noclone)) void run_path(const volatile uint64_t *p,unsigned condition,unsigned s5,unsigned gpos,unsigned epoch,unsigned pat,unsigned tag){
 mark(P23_S3,gpos,epoch,tag);
 if(pat==0U)r10_kernel(p,condition,s5,arith);
 else if(pat==1U)r10_rev_kernel(p,condition,s5,arith);
 else if(pat==2U)r10_p2_kernel(p,condition,s5,arith);
 else r10_p3_kernel(p,condition,s5,arith);
 if(condition==1 && tag==0)prefix_completed=1;
 if((tag>>8)==6)calib1_completed++;
 mark(P23_S6,gpos,epoch,tag);
}
/* 4-Pattern orthogonal S3 library (2F+2R, frozen from 4Pat, 3 continuous signatures):
 * pat=0: P0_FWD     [-1,+2,+1,+2] -> grid {27,30,33,36,39}
 * pat=1: P1_REV     [+1,-2,-1,-2] -> grid {24,27,30,33,36}
 * pat=2: P2_ALT_FWD [+3,-1,+3,-1] -> grid {27,30,33,36,39}
 * pat=3: P3_ALT_REV [-3,+1,-3,+1] -> grid {24,27,30,33,36}
 * gpos = sig_idx*8 + pos (1..24), each sig uses a completely disjoint 128 MB calib_arena slice.
 */
static __attribute__((noinline,noclone,section(".text.z_late"))) unsigned calibrate(unsigned sig_idx,unsigned pos,unsigned gpos,unsigned window,unsigned pat,uint64_t *h0_out){
 static const unsigned GRID_FWD[5]={27U,30U,33U,36U,39U};
 static const unsigned GRID_REV[5]={24U,27U,30U,33U,36U};
 unsigned is_rev=pat&1U;
 const unsigned *grid=is_rev?GRID_REV:GRID_FWD;
 unsigned epoch=(window-1)*4+pat+1,first=is_rev?22:27,last=is_rev?36:41;
 uint64_t attempt_idx=(uint64_t)(pos-1)*8+(window-1)*4+pat;
 const volatile uint64_t *sig_calib=calib_arena+(uint64_t)sig_idx*(128UL*1024*1024/8);
 uint64_t h0=0,c0_tested=0;
 mark(P23_S2,gpos,epoch,pat);
 /* 5-block stride-3 Calib-0 grid */
 for(unsigned i=0;i<5;i++){
  unsigned block=grid[i];
  uint64_t slot=attempt_idx*45+block-first;
  const volatile uint64_t *p=sig_calib+slot*3072;
  run_path(p,0,1,gpos,epoch,pat,(5U<<8)|block);
  calibration_wait();sink=public_sample((volatile uint64_t*)(p+block*8));
  mark(P23_C0,gpos,epoch,block);
  c0_tested|=UINT64_C(1)<<block;
  if(feedback.last_latency<70)h0|=UINT64_C(1)<<block;
 }
 *h0_out=h0;
 if(!h0){recorded_filter_mask=0;mark(42,gpos,epoch,64);return 64;}
 /* Outermost-First Calib-1 + up to 2 outward local fill-in steps */
 for(unsigned gi=0;gi<5;gi++){
  unsigned b=is_rev?grid[gi]:grid[4U-gi];
  if(!(h0&(UINT64_C(1)<<b)))continue;
  unsigned cand=64U;
  uint64_t slot=attempt_idx*45+15+b-first;
  const volatile uint64_t *p=sig_calib+slot*3072;
  run_path(p,1,1,gpos,epoch,pat,(6U<<8)|b);
  calibration_wait();sink=public_sample((volatile uint64_t*)(p+b*8));
  mark(P23_C1,gpos,epoch,b);
  if(feedback.last_latency>=70){
   cand=b;
  }else{
   for(unsigned step=1;step<=2;step++){
    unsigned nb=is_rev?(b-step):(b+step);
    if(nb<first || nb>last)break;
    if(!(c0_tested&(UINT64_C(1)<<nb))){
     slot=attempt_idx*45+nb-first;
     p=sig_calib+slot*3072;
     run_path(p,0,1,gpos,epoch,pat,(5U<<8)|nb);
     calibration_wait();sink=public_sample((volatile uint64_t*)(p+nb*8));
     mark(P23_C0,gpos,epoch,nb);
     c0_tested|=UINT64_C(1)<<nb;
     if(feedback.last_latency<70)h0|=UINT64_C(1)<<nb;
     else break;
    }else if(!(h0&(UINT64_C(1)<<nb))){
     break;
    }
    slot=attempt_idx*45+15+nb-first;
    p=sig_calib+slot*3072;
    run_path(p,1,1,gpos,epoch,pat,(6U<<8)|nb);
    calibration_wait();sink=public_sample((volatile uint64_t*)(p+nb*8));
    mark(P23_C1,gpos,epoch,nb);
    if(feedback.last_latency>=70){cand=nb;break;}
   }
  }
  *h0_out=h0;
  if(cand<64U){
   slot=attempt_idx*45+30+cand-first;
   p=sig_calib+slot*3072;
   run_path(p,0,0,gpos,epoch,pat,(4U<<8)|cand);
   calibration_wait();sink=public_sample((volatile uint64_t*)(p+cand*8));
   mark(P23_CS4,gpos,epoch,cand);
   if(feedback.last_latency>=70){
    slot=2880+attempt_idx*15+cand-first;
    p=sig_calib+slot*3072;
    run_path(p,0,1,gpos,epoch,pat,(5U<<8)|64U|cand);
    calibration_wait();sink=public_sample((volatile uint64_t*)(p+cand*8));
    mark(P23_C0,gpos,epoch,64U|cand);
    if(feedback.last_latency<70){recorded_filter_mask=UINT64_C(1)<<cand;mark(42,gpos,epoch,cand);return cand;}
    recorded_filter_mask=0;mark(42,gpos,epoch,64U|cand);return 64;
   }
  }
 }
 recorded_filter_mask=0;mark(42,gpos,epoch,64);return 64;
}
static __attribute__((noinline,noclone,section(".text.z_late"))) void measure_position(unsigned sig_idx,unsigned pos,unsigned gpos,const volatile uint64_t *ctrl){
 unsigned epoch=1,pat=0,b=64;uint64_t added=0;
 mark(P23_S0,gpos,0,0);mark(P23_S1,gpos,0,0);
 for(unsigned window=1;window<=2;window++){
  for(pat=0;pat<4;pat++){
   epoch=(window-1)*4+pat+1;b=calibrate(sig_idx,pos,gpos,window,pat,&added);
   if(b<64)goto locked;
  }
  if(window==1)fixed_flush(gpos,1);
 }
 pat=3;
locked:
 /* One prelocked S7 probe only; no post-S7 diagnostics or sentinels. */
 run_path(ctrl,public_mode,1,gpos,epoch,pat,0);
 alu_wait();mark(P23_S7,gpos,epoch,0);
 if(b<64)sink=public_sample((volatile uint64_t*)(ctrl+b*8));
 mark(P23_S7,gpos,epoch,1);
}

int main(int argc,char **argv){
 uint64_t sig_final_results[3][LIMBS]={0};
 if(argc!=2 || strlen(argv[1])!=8)return 2;
 int group_index=-1;
 for(int g=0;g<8;g++)if(strcmp(argv[1],GROUP_LABELS[g])==0){group_index=g;break;}
 if(group_index<0)return 2;
 /* 3x disjoint cold pools at exact same MAP_FIXED_NOREPLACE bases as 4Pat */
 volatile uint64_t *arena=mmap((void*)0x500000000000ULL,384UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 if(arena==MAP_FAILED)return 3;
 madvise((void*)arena,384UL*1024*1024,MADV_NOHUGEPAGE);
 arith=(rsa_state*)(arena+0xc00000/8);unsigned failed=0;

 flush_arena=mmap((void*)0x510000000000ULL,96UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 calib_arena=mmap((void*)0x520000000000ULL,384UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 if(calib_arena==MAP_FAILED||flush_arena==MAP_FAILED)return 4;
 madvise((void*)calib_arena,384UL*1024*1024,MADV_NOHUGEPAGE);
 madvise((void*)flush_arena,96UL*1024*1024,MADV_NOHUGEPAGE);

 for(unsigned sig=0;sig<3;sig++){
  for(unsigned pos=1;pos<=8;pos++){
   unsigned gpos=sig*8U+pos;
   public_mode=(unsigned)(argv[1][pos-1]-'0');
   terminal_position=gpos;
   if(sig==0 && pos==1){
    cp(P23_PREP_BEGIN,0);
    initialize_public(arith);
    public_square(arith);square_completed=1;
    for(unsigned i=0;i<LIMBS;i++)arith->result[i]=arith->square[i];
    int oracle_ok=result_equal(arith->square,all_square[group_index][0]);
    cp(P23_COMMON_SQUARE_END,0);
    if(!oracle_ok){failed=9;goto end;}
   }else if(pos==1){
    mark(P23_PREP_BEGIN,gpos,1,0);
    initialize_public(arith);
    public_square(arith);square_completed++;
    for(unsigned i=0;i<LIMBS;i++)arith->result[i]=arith->square[i];
    if(!result_equal(arith->square,all_square[group_index][0])){failed=10+gpos;goto end;}
    mark(P23_COMMON_SQUARE_END,gpos,1,0);
    mark(31,gpos,1,0);
   }else{
    for(unsigned i=0;i<LIMBS;i++)arith->rin[i]=arith->result[i];
    mark(P23_PREP_BEGIN,gpos,1,0);
    public_square(arith);square_completed++;
    for(unsigned i=0;i<LIMBS;i++)arith->result[i]=arith->square[i];
    if(!result_equal(arith->square,all_square[group_index][pos-1])){failed=10+gpos;goto end;}
    mark(P23_COMMON_SQUARE_END,gpos,1,0);
    mark(31,gpos,1,0);
   }
   const volatile uint64_t *ctrl=arena+((uint64_t)sig*128UL*1024*1024+(uint64_t)(pos-1)*16UL*1024*1024+0x800000)/8;
   measure_position(sig,pos,gpos,ctrl);
   if(public_mode){resume_multiply(arith);multiply_completed++;}
   mark(30,gpos,1,0);
   if(!result_equal(arith->result,all_result[group_index][pos-1])){failed=40+gpos;goto end;}
  }
  for(unsigned i=0;i<LIMBS;i++)sig_final_results[sig][i]=arith->result[i];
 }

end:
 if(failed)p23_checkpoint(P23_INVALID,terminal_position,1,failed,&feedback);
 p23_checkpoint(P23_END,terminal_position,1,failed,&feedback);
 printf("mode=%u failed=%u square_completed=%u multiply_completed=%u prefix_completed=%u calib1_completed=%u",public_mode,failed,square_completed,multiply_completed,prefix_completed,calib1_completed);
 for(unsigned s=0;s<3;s++){
  printf(" sig%u_result=",s+1);
  for(int i=LIMBS-1;i>=0;i--)printf("%016" PRIx64,sig_final_results[s][i]);
 }
 printf(" result=");for(int i=LIMBS-1;i>=0;i--)printf("%016" PRIx64,arith->result[i]);
 puts("");return 0;
}
