#include "japic_jerryscript.h"
#include <stdio.h>
const japic_plugin_t *japic_std_base64_plugin(void);
int main(void) { japic_jerryscript_t i; japic_handle_t e=JAPIC_INVALID_HANDLE; const japic_plugin_t *p=japic_std_base64_plugin(); int r=0,ok;
    if (japic_jerryscript_init(&i)!=JAPIC_OK || p==NULL || p->initialize(&i.env,&e)!=JAPIC_OK || japic_jerryscript_publish_global(&i,"japicStdBase64",e)!=JAPIC_OK) return 1;
    ok=japic_jerryscript_eval_bool(&i,"japicStdBase64.encode('hello')==='aGVsbG8='",&r)==JAPIC_OK&&r;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.decode('aGVsbG8=')[0]===104&&japicStdBase64.decode('aGVsbG8=').byteLength===5",&r)==JAPIC_OK&&r;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.decode('bad')",&r)!=JAPIC_OK;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.encode('')===''&&japicStdBase64.decode('').byteLength===0&&japicStdBase64.encode('f')==='Zg=='&&japicStdBase64.encode('fo')==='Zm8='&&japicStdBase64.encode('foo')==='Zm9v'",&r)==JAPIC_OK&&r;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.decode('A===')",&r)!=JAPIC_OK;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.decode('AA=A')",&r)!=JAPIC_OK;
    ok=ok&&japic_jerryscript_eval_bool(&i,"japicStdBase64.decode('AB==')",&r)!=JAPIC_OK;
    if(p->shutdown)p->shutdown(&i.env); japic_jerryscript_shutdown(&i); puts(ok?"[PASS] JerryScript standard base64 smoke":"[FAIL] JerryScript standard base64 smoke"); return ok?0:2; }
