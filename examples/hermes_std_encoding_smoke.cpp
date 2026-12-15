#include "japic.h"
#include "hermes_script_buffer.h"
#include <jsi/jsi.h>
#include <cstdio>
#include <memory>
extern "C" const japic_plugin_t *japic_std_encoding_plugin(void);
namespace japic_hermes { std::unique_ptr<facebook::jsi::Runtime> create_runtime(); japic_env_t *get_env(facebook::jsi::Runtime &); japic_status_t publish_global(facebook::jsi::Runtime &, const char *, japic_handle_t); }
static bool eval_true(facebook::jsi::Runtime &r, const char *s) { try { auto v = r.evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>(s), "std-encoding-smoke"); return v.isBool() && v.getBool(); } catch (...) { return false; } }
int main() { try { auto r = japic_hermes::create_runtime(); auto *env = japic_hermes::get_env(*r); auto *p = japic_std_encoding_plugin(); japic_handle_t e = JAPIC_INVALID_HANDLE; bool ok = env && p && p->initialize(env, &e) == JAPIC_OK && japic_hermes::publish_global(*r, "japicStdEncoding", e) == JAPIC_OK; ok = ok && eval_true(*r, "japicStdEncoding.decode(japicStdEncoding.encode('hello'))==='hello'"); ok = ok && eval_true(*r, "japicStdEncoding.encode('hello').byteLength===5"); ok = ok && eval_true(*r, "japicStdEncoding.decode(new Uint8Array([0xc3,0xa9]))==='é'"); try { (void)r->evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>("japicStdEncoding.decode(new Uint8Array([0xff]))"), "std-encoding-smoke"); ok = false; } catch (...) {} if (p && p->shutdown) (void)p->shutdown(env); r.reset(); std::puts(ok ? "[PASS] Hermes standard encoding smoke" : "[FAIL] Hermes standard encoding smoke"); return ok ? 0 : 2; } catch (...) { return 3; } }
