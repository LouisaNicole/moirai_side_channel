#include "workloads/arithmetic_original.inc"
#include "protocol.h"
#include "workloads/arithmetic_prefix.inc"
#include "calibration_plan.h"
#include "workloads/public_oracle.h"
#include "workloads/eight_oracle.h"

P23State feedback;
static unsigned terminal_position=1;

static volatile unsigned public_mode;
static volatile unsigned square_completed,multiply_completed;
static volatile unsigned negative_control_diagnostic;
static volatile unsigned prefix_completed,calib1_completed;

static volatile uint64_t sink;
static volatile uint64_t recorded_filter_mask;
static rsa_state *arith;
static rsa_state *observer_calib_arith;

/* Phase 7 cross-ASID S4 switch control (read by controlled_kernel.S) */
uint64_t g_cross_asid_s4 = 0;
uint64_t g_cur_pos = 1;
uint64_t g_cur_epoch = 1;

__attribute__((naked,noinline)) void p23_checkpoint(uint64_t k,uint64_t p,uint64_t e,uint64_t t,P23State *s){__asm__ volatile("nop; ret");}
__attribute__((noinline)) uint64_t public_sample(volatile uint64_t *p){return *p;}
static void cp(unsigned kind,unsigned tag){p23_checkpoint(kind,1,1,tag,&feedback);}
static void mark(unsigned kind,unsigned pos,unsigned epoch,unsigned tag){p23_checkpoint(kind,pos,epoch,tag,&feedback);}

/* Called from controlled_kernel.S right before and after S4 during formal execution */
__attribute__((noinline)) void p7_enter_victim_s4(void){
    p23_checkpoint(P23_CTX_SWITCH, g_cur_pos, g_cur_epoch, 1, &feedback);
}
__attribute__((noinline)) void p7_exit_victim_s4(void){
    p23_checkpoint(P23_CTX_SWITCH, g_cur_pos, g_cur_epoch, 0, &feedback);
}

static __attribute__((noinline)) void alu_wait(void){__asm__ volatile(".rept 512\n add $1, %%rax\n .endr":::"rax","cc","memory");}
static __attribute__((noinline)) void calibration_wait(void){__asm__ volatile(".rept 2048\n add $1, %%rax\n .endr":::"rax","cc","memory");}

__attribute__((noinline)) void public_square(rsa_state *s){mod_mul(s,s->rin,s->rin,s->square);}
__attribute__((noinline)) uint64_t public_conditional_multiply(rsa_state *s){mod_mul_prefix(s,s->result,s->base,s->result);return s->result[0]&1ULL;}
static void initialize_public(rsa_state *s){
 for(unsigned i=0;i<LIMBS;i++){s->n[i]=modulus[i];s->base[i]=base_value[i];s->rin[i]=rin_value[i];s->square[i]=s->result[i]=s->acc[i]=s->term[i]=s->tmp[i]=0;}
}
static int result_equal(const uint64_t *a,const volatile uint64_t *b){uint64_t diff=0;for(unsigned i=0;i<LIMBS;i++)diff|=a[i]^b[i];return diff==0;}

__attribute__((noinline)) void resume_multiply(rsa_state *s){
 for(unsigned bit=1;bit<LIMBS*64;bit++){
  if((s->base[bit>>6]>>(bit&63))&1){mod_add(s,s->acc,s->term,s->tmp);for(unsigned i=0;i<LIMBS;i++)s->acc[i]=s->tmp[i];}
  mod_add(s,s->term,s->term,s->tmp);for(unsigned i=0;i<LIMBS;i++)s->term[i]=s->tmp[i];
 }
 for(unsigned i=0;i<LIMBS;i++)s->result[i]=s->acc[i];
}

static volatile uint64_t *calib_arena,*flush_arena,*pre_shift_arena;
static unsigned flush_count;
extern uint64_t r10_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t r10_rev_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t r10_p2_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t r10_p3_kernel(const volatile uint64_t*,uint64_t,uint64_t,rsa_state*);
extern uint64_t chase_page(const volatile uint64_t*);

static inline unsigned reverse10(unsigned v){unsigned r=0;for(unsigned j=0;j<10;j++){r=(r<<1)|(v&1);v>>=1;}return r;}

static __attribute__((noinline,noclone)) void pre_shift_background(unsigned pages){
 if(!pages)return;
 uint64_t dep=0;
 for(unsigned i=0;i<pages;i++){
  unsigned page=reverse10(i)^0x2aaU;
  dep=chase_page(pre_shift_arena+(uint64_t)page*512+(dep&1));
  if((i&63U)==63U)p23_checkpoint(P23_WARM,0,0,(0xFFU<<16)|((i+1)/64),&feedback);
 }
 sink=dep;
}

static __attribute__((noinline,noclone)) void fixed_flush(unsigned pos,unsigned pages,unsigned reason){
 unsigned id=++flush_count;
 const volatile uint64_t *arena=flush_arena+(uint64_t)(id-1)*1024*512;
 uint64_t dep=0;
 mark(40,pos,0,(id<<8)|reason);
 for(unsigned i=0;i<pages;i++){
  unsigned page=reverse10(i)^0x155U;
  dep=chase_page(arena+(uint64_t)page*512+(dep&1));
  if((i&63U)==63U)p23_checkpoint(P23_WARM,pos,0,(id<<16)|((i+1)/64),&feedback);
 }
 sink=dep;mark(41,pos,0,(id<<8)|reason);
}

static __attribute__((noinline,noclone)) void run_path(const volatile uint64_t *p,unsigned condition,unsigned s5,unsigned pos,unsigned epoch,unsigned pat,unsigned tag,rsa_state *st,unsigned cross_asid){
 uint64_t flags = (uint64_t)(s5 & 1U) | ((uint64_t)(cross_asid & 1U) << 1);
 mark(P23_S3,pos,epoch,tag);
 if(pat==0U)r10_kernel(p,condition,flags,st);
 else if(pat==1U)r10_rev_kernel(p,condition,flags,st);
 else if(pat==2U)r10_p2_kernel(p,condition,flags,st);
 else r10_p3_kernel(p,condition,flags,st);
 if(condition==1 && tag==0)prefix_completed=1;
 if((tag>>8)==6)calib1_completed++;
 mark(P23_S6,pos,epoch,tag);
}

/* Observer-only S2 self-calibration (strictly inside ASID 0, zero Victim contact) */
static __attribute__((noinline,noclone)) unsigned calibrate(unsigned pos,unsigned window,unsigned pat,uint64_t *h0_out){
 static const unsigned GRID_FWD[5]={27U,30U,33U,36U,39U};
 static const unsigned GRID_REV[5]={24U,27U,30U,33U,36U};
 unsigned is_rev=pat&1U;
 const unsigned *grid=is_rev?GRID_REV:GRID_FWD;
 unsigned epoch=(window-1)*2+pat+1,first=is_rev?22:27,last=is_rev?36:41;
 uint64_t attempt_idx=(uint64_t)(pos-1)*6+(window-1)*2+pat;
 uint64_t h0=0,c0_tested=0;
 mark(P23_S2,pos,epoch,pat);
 for(unsigned i=0;i<5;i++){
  unsigned block=grid[i];
  uint64_t slot=attempt_idx*45+block-first;
  const volatile uint64_t *p=calib_arena+slot*3072;
  run_path(p,0,1,pos,epoch,pat,(5U<<8)|block,observer_calib_arith,0);
  calibration_wait();sink=public_sample((volatile uint64_t*)(p+block*8));
  mark(P23_C0,pos,epoch,block);
  c0_tested|=UINT64_C(1)<<block;
  if(feedback.last_latency<70)h0|=UINT64_C(1)<<block;
 }
 *h0_out=h0;
 if(!h0){recorded_filter_mask=0;mark(42,pos,epoch,64);return 64;}
 for(unsigned gi=0;gi<5;gi++){
  unsigned b=is_rev?grid[gi]:grid[4U-gi];
  if(!(h0&(UINT64_C(1)<<b)))continue;
  unsigned cand=64U;
  uint64_t slot=attempt_idx*45+15+b-first;
  const volatile uint64_t *p=calib_arena+slot*3072;
  run_path(p,1,1,pos,epoch,pat,(6U<<8)|b,observer_calib_arith,0);
  calibration_wait();sink=public_sample((volatile uint64_t*)(p+b*8));
  mark(P23_C1,pos,epoch,b);
  if(feedback.last_latency>=70){
   cand=b;
  }else{
   for(unsigned step=1;step<=2;step++){
    unsigned nb=is_rev?(b-step):(b+step);
    if(nb<first || nb>last)break;
    if(!(c0_tested&(UINT64_C(1)<<nb))){
     slot=attempt_idx*45+nb-first;
     p=calib_arena+slot*3072;
     run_path(p,0,1,pos,epoch,pat,(5U<<8)|nb,observer_calib_arith,0);
     calibration_wait();sink=public_sample((volatile uint64_t*)(p+nb*8));
     mark(P23_C0,pos,epoch,nb);
     c0_tested|=UINT64_C(1)<<nb;
     if(feedback.last_latency<70)h0|=UINT64_C(1)<<nb;
     else break;
    }else if(!(h0&(UINT64_C(1)<<nb))){
     break;
    }
    slot=attempt_idx*45+15+nb-first;
    p=calib_arena+slot*3072;
    run_path(p,1,1,pos,epoch,pat,(6U<<8)|nb,observer_calib_arith,0);
    calibration_wait();sink=public_sample((volatile uint64_t*)(p+nb*8));
    mark(P23_C1,pos,epoch,nb);
    if(feedback.last_latency>=70){cand=nb;break;}
   }
  }
  *h0_out=h0;
  if(cand<64U){
   slot=attempt_idx*45+30+cand-first;
   p=calib_arena+slot*3072;
   run_path(p,0,0,pos,epoch,pat,(4U<<8)|cand,observer_calib_arith,0);
   calibration_wait();sink=public_sample((volatile uint64_t*)(p+cand*8));
   mark(P23_CS4,pos,epoch,cand);
   if(feedback.last_latency>=70){
    slot=2880+attempt_idx*15+cand-first;
    p=calib_arena+slot*3072;
    run_path(p,0,1,pos,epoch,pat,(5U<<8)|64U|cand,observer_calib_arith,0);
    calibration_wait();sink=public_sample((volatile uint64_t*)(p+cand*8));
    mark(P23_C0,pos,epoch,64U|cand);
    if(feedback.last_latency<70){recorded_filter_mask=UINT64_C(1)<<cand;mark(42,pos,epoch,cand);return cand;}
    recorded_filter_mask=0;mark(42,pos,epoch,64U|cand);return 64;
   }
  }
 }
 recorded_filter_mask=0;mark(42,pos,epoch,64);return 64;
}

static __attribute__((noinline,noclone)) void measure_position(unsigned pos,const volatile uint64_t *ctrl){
 unsigned epoch=1,pat=0,b=64;uint64_t added=0;
 mark(P23_S0,pos,0,0);mark(P23_S1,pos,0,0);
 for(unsigned window=1;window<=3;window++){
  for(pat=0;pat<2;pat++){
   epoch=(window-1)*2+pat+1;b=calibrate(pos,window,pat,&added);
   if(b<64)goto locked;
  }
  if(window==1)fixed_flush(pos,256,1);
  else if(window==2)fixed_flush(pos,512,2);
 }
 pat=1;
locked:
 /* Formal S3 (ASID 0) -> CTX_SWITCH(0->1) -> S4 (ASID 1 Victim) -> CTX_SWITCH(1->0) -> S5/S6/S7 (ASID 0) */
 run_path(ctrl,public_mode,1,pos,epoch,pat,0,arith,1);
 alu_wait();mark(P23_S7,pos,epoch,0);
 if(b<64)sink=public_sample((volatile uint64_t*)(ctrl+b*8));
 mark(P23_S7,pos,epoch,1);
}

int main(int argc,char **argv){
 if((argc!=2 && argc!=3) || strlen(argv[1])!=8)return 2;
 unsigned pre_shift_pages=(argc==3)?(unsigned)strtoul(argv[2],NULL,10):0U;
 if(pre_shift_pages>1024U)return 2;
 int group_index=-1;
 for(int g=0;g<8;g++)if(strcmp(argv[1],GROUP_LABELS[g])==0){group_index=g;break;}
 if(group_index<0)return 2;

 volatile uint64_t *arena=mmap((void*)0x500000000000ULL,128UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 if(arena==MAP_FAILED)return 3;
 madvise((void*)arena,128UL*1024*1024,MADV_NOHUGEPAGE);
 arith=(rsa_state*)(arena+0xc00000/8);
 observer_calib_arith=(rsa_state*)(arena+0xd00000/8);
 initialize_public(observer_calib_arith);
 unsigned failed=0;

 flush_arena=mmap((void*)0x510000000000ULL,64UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 calib_arena=mmap((void*)0x520000000000ULL,128UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 pre_shift_arena=mmap((void*)0x530000000000ULL,8UL*1024*1024,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE,-1,0);
 if(calib_arena==MAP_FAILED||flush_arena==MAP_FAILED||pre_shift_arena==MAP_FAILED)return 4;
 madvise((void*)calib_arena,128UL*1024*1024,MADV_NOHUGEPAGE);
 madvise((void*)flush_arena,64UL*1024*1024,MADV_NOHUGEPAGE);
 madvise((void*)pre_shift_arena,8UL*1024*1024,MADV_NOHUGEPAGE);

 /* Start Pin tracing BEFORE ASID 0 touches arith VA so ChampSim translates BOTH ASID 0 and ASID 1 */
 cp(P23_S0, 0);
 sink = *(const volatile uint64_t*)arith;
 p23_checkpoint(P23_ASID_PROBE, (uint64_t)(uintptr_t)arith, 0, 0, &feedback);
 /* Independent starting-state background shift strictly inside ASID 0 (neutral reverse10, zero poisoning) */
 pre_shift_background(pre_shift_pages);
 mark(P23_CTX_SWITCH, 0, 0, 1); /* 0 -> 1 (Victim) */
 sink = *(const volatile uint64_t*)arith;
 p23_checkpoint(P23_ASID_PROBE, (uint64_t)(uintptr_t)arith, 0, 1, &feedback);

 for(unsigned pos=1;pos<=8;pos++){
  public_mode=(unsigned)(argv[1][pos-1]-'0');
  terminal_position=pos;
  /* Currently in ASID 1 (Victim): execute Victim public_square */
  if(pos==1){
   cp(P23_PREP_BEGIN,0);
   initialize_public(arith);
   public_square(arith);square_completed=1;
   for(unsigned i=0;i<LIMBS;i++)arith->result[i]=arith->square[i];
   int oracle_ok=result_equal(arith->square,all_square[group_index][0]);
   cp(P23_COMMON_SQUARE_END,0);
   if(!oracle_ok){failed=9;goto end;}
  }else{
   for(unsigned i=0;i<LIMBS;i++)arith->rin[i]=arith->result[i];
   mark(P23_PREP_BEGIN,pos,1,0);
   public_square(arith);square_completed++;
   for(unsigned i=0;i<LIMBS;i++)arith->result[i]=arith->square[i];
   if(!result_equal(arith->square,all_square[group_index][pos-1])){failed=10+pos;goto end;}
   mark(P23_COMMON_SQUARE_END,pos,1,0);
   mark(31,pos,1,0);
  }
  /* Switch Victim (ASID 1) -> Observer (ASID 0) for S2/S3/S5/S7 */
  mark(P23_CTX_SWITCH, pos, 0, 0);
  const volatile uint64_t *ctrl=arena+((uint64_t)(pos-1)*16UL*1024*1024+0x800000)/8;
  measure_position(pos,ctrl);

  /* Switch Observer (ASID 0) -> Victim (ASID 1) for conditional resume_multiply & Oracle check */
  mark(P23_CTX_SWITCH, pos, 9, 1);
  if(public_mode){resume_multiply(arith);multiply_completed++;}
  mark(30,pos,1,0);
  if(!result_equal(arith->result,all_result[group_index][pos-1])){failed=20+pos;goto end;}
 }

end:
 if(failed)p23_checkpoint(P23_INVALID,terminal_position,1,failed,&feedback);
 p23_checkpoint(P23_END,terminal_position,1,failed,&feedback);
 printf("mode=%u failed=%u square_completed=%u multiply_completed=%u prefix_completed=%u calib1_completed=%u result=",public_mode,failed,square_completed,multiply_completed,prefix_completed,calib1_completed);
 for(int i=LIMBS-1;i>=0;i--)printf("%016" PRIx64,arith->result[i]);
 puts("");return 0;
}
