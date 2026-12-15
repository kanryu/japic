#include "japic_espruino.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" const japic_plugin_t *japic_std_process_plugin(void);
static bool eval_true(japic_espruino_t *i, japic_handle_t e, const char *s)
{
    uint8_t *r = nullptr; size_t n = 0;
    auto st = japic_espruino_eval(i, e, s, std::strlen(s), &r, &n);
    bool ok = st == JAPIC_OK && n == 4 && std::memcmp(r, "true", 4) == 0;
    std::free(r); return ok;
}
int main()
{
    japic_espruino_t i; if (japic_espruino_init(&i) != JAPIC_OK) return 1;
    auto *p = japic_std_process_plugin(); japic_handle_t e = JAPIC_INVALID_HANDLE;
    bool ok = p && p->initialize(&i.env, &e) == JAPIC_OK;
    ok = ok && eval_true(&i, e, "typeof __japic_eval_target.cwd()==='string'&&__japic_eval_target.cwd().length>0");
    ok = ok && eval_true(&i, e, "typeof __japic_eval_target.pid()==='number'&&__japic_eval_target.pid()>0");
    ok = ok && eval_true(&i, e, "typeof __japic_eval_target.platform()==='string'");
    if (p && p->shutdown) (void)p->shutdown(&i.env); japic_espruino_shutdown(&i);
    std::puts(ok ? "[PASS] Espruino standard process smoke" : "[FAIL] Espruino standard process smoke");
    return ok ? 0 : 2;
}
