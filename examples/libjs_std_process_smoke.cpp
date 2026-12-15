#include "japic_libjs.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" const japic_plugin_t *japic_std_process_plugin(void);
static bool eval_true(japic_libjs_t *i, const char *s)
{
    uint8_t *r = nullptr; size_t n = 0;
    auto st = japic_libjs_eval(i, JAPIC_INVALID_HANDLE, s, std::strlen(s), &r, &n);
    bool ok = st == JAPIC_OK && n == 4 && std::memcmp(r, "true", 4) == 0;
    std::free(r); return ok;
}
int main()
{
    japic_libjs_t i{}; if (japic_libjs_init(&i) != JAPIC_OK) return 1;
    auto *p = japic_std_process_plugin(); japic_handle_t e = JAPIC_INVALID_HANDLE;
    bool ok = p && p->initialize(&i.env, &e) == JAPIC_OK &&
        japic_libjs_publish_global(&i, "japicStdProcess", e) == JAPIC_OK;
    ok = ok && eval_true(&i, "typeof japicStdProcess.cwd()==='string'&&japicStdProcess.cwd().length>0");
    ok = ok && eval_true(&i, "typeof japicStdProcess.pid()==='number'&&japicStdProcess.pid()>0");
    ok = ok && eval_true(&i, "typeof japicStdProcess.platform()==='string'");
    if (p && p->shutdown) (void)p->shutdown(&i.env); japic_libjs_shutdown(&i);
    std::puts(ok ? "[PASS] LibJS standard process smoke" : "[FAIL] LibJS standard process smoke");
    return ok ? 0 : 2;
}
