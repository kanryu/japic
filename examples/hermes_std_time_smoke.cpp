#include "japic.h"
#include "hermes_script_buffer.h"
#include <jsi/jsi.h>
#include <cstdio>
#include <memory>
extern "C" const japic_plugin_t *japic_std_time_plugin(void);
namespace japic_hermes { std::unique_ptr<facebook::jsi::Runtime> create_runtime(); japic_env_t *get_env(facebook::jsi::Runtime &); japic_status_t publish_global(facebook::jsi::Runtime &,const char *,japic_handle_t); }
static bool eval_true(facebook::jsi::Runtime&r,const char*s){try{auto v=r.evaluateJavaScript(std::make_shared<JapicHermesScriptBuffer>(s),"std-time-smoke");return v.isBool()&&v.getBool();}catch(...){return false;}}
int main(){try{auto r=japic_hermes::create_runtime();auto*env=japic_hermes::get_env(*r);auto*p=japic_std_time_plugin();japic_handle_t e=JAPIC_INVALID_HANDLE;bool ok=env&&p&&p->initialize(env,&e)==JAPIC_OK&&japic_hermes::publish_global(*r,"japicStdTime",e)==JAPIC_OK;ok=ok&&eval_true(*r,"typeof japicStdTime.now()==='number'&&japicStdTime.now()>0");ok=ok&&eval_true(*r,"typeof japicStdTime.monotonicNow()==='number'&&japicStdTime.monotonicNow()>=0");ok=ok&&eval_true(*r,"(function(){var a=japicStdTime.monotonicNow();var b=japicStdTime.monotonicNow();return b>=a;})()");if(p&&p->shutdown)p->shutdown(env);r.reset();std::puts(ok?"[PASS] Hermes standard time smoke":"[FAIL] Hermes standard time smoke");return ok?0:2;}catch(...){return 3;}}
