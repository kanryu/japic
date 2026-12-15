#include "japic_jerryscript.h"
#include <stdio.h>
const japic_plugin_t *japic_std_process_plugin(void);
int main(void)
{
    japic_jerryscript_t i; japic_handle_t e = JAPIC_INVALID_HANDLE; int r = 0;
    const japic_plugin_t *p = japic_std_process_plugin(); int ok;
    if (!p || japic_jerryscript_init(&i) != JAPIC_OK || p->initialize(&i.env, &e) != JAPIC_OK ||
        japic_jerryscript_publish_global(&i, "japicStdProcess", e) != JAPIC_OK) return 1;
    ok = japic_jerryscript_eval_bool(&i, "typeof japicStdProcess.cwd()==='string'&&japicStdProcess.cwd().length>0", &r) == JAPIC_OK && r;
    ok = ok && japic_jerryscript_eval_bool(&i, "typeof japicStdProcess.pid()==='number'&&japicStdProcess.pid()>0", &r) == JAPIC_OK && r;
    ok = ok && japic_jerryscript_eval_bool(&i, "typeof japicStdProcess.platform()==='string'", &r) == JAPIC_OK && r;
    if (p->shutdown) (void)p->shutdown(&i.env); japic_jerryscript_shutdown(&i);
    puts(ok ? "[PASS] JerryScript standard process smoke" : "[FAIL] JerryScript standard process smoke"); return ok ? 0 : 2;
}
