#include "japic_espruino.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" const japic_plugin_t *japic_std_base64_plugin(void);
static bool eval_true(japic_espruino_t *i,japic_handle_t e,const char *s){uint8_t *r=nullptr;size_t n=0;auto st=japic_espruino_eval(i,e,s,std::strlen(s),&r,&n);bool ok=st==JAPIC_OK&&n==4&&std::memcmp(r,"true",4)==0;std::free(r);return ok;}
int main(){japic_espruino_t i;if(japic_espruino_init(&i)!=JAPIC_OK)return 1;auto *p=japic_std_base64_plugin();japic_handle_t e=JAPIC_INVALID_HANDLE;bool ok=p&&p->initialize(&i.env,&e)==JAPIC_OK;ok=ok&&eval_true(&i,e,"__japic_eval_target.encode('hello')==='aGVsbG8='");ok=ok&&eval_true(&i,e,"__japic_eval_target.decode('aGVsbG8=')[0]===104&&__japic_eval_target.decode('aGVsbG8=').byteLength===5");uint8_t *r=nullptr;size_t n=0;ok=ok&&japic_espruino_eval(&i,e,"__japic_eval_target.decode('bad')",sizeof("__japic_eval_target.decode('bad')")-1u,&r,&n)!=JAPIC_OK;std::free(r);if(p&&p->shutdown)p->shutdown(&i.env);japic_espruino_shutdown(&i);std::puts(ok?"[PASS] Espruino standard base64 smoke":"[FAIL] Espruino standard base64 smoke");return ok?0:2;}
