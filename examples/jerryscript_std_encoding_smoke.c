#include "japic_jerryscript.h"
#include <stdio.h>
const japic_plugin_t *japic_std_encoding_plugin(void);
int main(void)
{
    japic_jerryscript_t i; japic_handle_t e = JAPIC_INVALID_HANDLE; int r = 0, ok;
    const japic_plugin_t *p = japic_std_encoding_plugin();
    if (!p || japic_jerryscript_init(&i) != JAPIC_OK || p->initialize(&i.env, &e) != JAPIC_OK ||
        japic_jerryscript_publish_global(&i, "japicStdEncoding", e) != JAPIC_OK) return 1;
    ok = japic_jerryscript_eval_bool(&i, "japicStdEncoding.decode(japicStdEncoding.encode('hello'))==='hello'", &r) == JAPIC_OK && r;
    ok = ok && japic_jerryscript_eval_bool(&i, "japicStdEncoding.encode('hello').byteLength===5", &r) == JAPIC_OK && r;
    ok = ok && japic_jerryscript_eval_bool(&i, "japicStdEncoding.decode(new Uint8Array([0xc3,0xa9]))==='é'", &r) == JAPIC_OK && r;
    ok = ok && japic_jerryscript_eval_bool(&i, "japicStdEncoding.decode(new Uint8Array([0xff]))", &r) != JAPIC_OK;
    if (p->shutdown) (void)p->shutdown(&i.env); japic_jerryscript_shutdown(&i);
    puts(ok ? "[PASS] JerryScript standard encoding smoke" : "[FAIL] JerryScript standard encoding smoke"); return ok ? 0 : 2;
}
