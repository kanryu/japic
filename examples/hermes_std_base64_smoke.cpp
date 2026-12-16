#include "japic.h"
#include "hermes_script_buffer.h"
#include <jsi/jsi.h>
#include <cstdio>
#include <memory>
extern "C" const japic_plugin_t *japic_std_base64_plugin(void);
namespace japic_hermes { std::unique_ptr<facebook::jsi::Runtime> create_runtime(); japic_env_t *get_env(facebook::jsi::Runtime &); japic_status_t publish_global(facebook::jsi::Runtime &, const char *, japic_handle_t); }
static bool eval_true(facebook::jsi::Runtime &r,const char *s){try{auto v=r.evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>(s),"std-base64-smoke");return v.isBool()&&v.getBool();}catch(...){return false;}}
int main(){try{auto r=japic_hermes::create_runtime();auto *env=japic_hermes::get_env(*r);auto *p=japic_std_base64_plugin();japic_handle_t e=JAPIC_INVALID_HANDLE;bool ok=env&&p&&p->initialize(env,&e)==JAPIC_OK&&japic_hermes::publish_global(*r,"japicStdBase64",e)==JAPIC_OK;ok=ok&&eval_true(*r,"japicStdBase64.encode('hello')==='aGVsbG8='");ok=ok&&eval_true(*r,"japicStdBase64.decode('aGVsbG8=')[0]===104&&japicStdBase64.decode('aGVsbG8=').byteLength===5");ok=ok&&eval_true(*r,"japicStdBase64.encode('')===''&&japicStdBase64.decode('').byteLength===0&&japicStdBase64.encode('f')==='Zg=='&&japicStdBase64.encode('fo')==='Zm8='&&japicStdBase64.encode('foo')==='Zm9v'");ok=ok&&!eval_true(*r,"japicStdBase64.decode('A===')");ok=ok&&!eval_true(*r,"japicStdBase64.decode('AA=A')");ok=ok&&!eval_true(*r,"japicStdBase64.decode('AB==')");try{(void)r->evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>("japicStdBase64.decode('bad')"),"std-base64-smoke");ok=false;}catch(...){ }if(p&&p->shutdown)p->shutdown(env);r.reset();std::puts(ok?"[PASS] Hermes standard base64 smoke":"[FAIL] Hermes standard base64 smoke");return ok?0:2;}catch(...){return 3;}}
