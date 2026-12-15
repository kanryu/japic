#include "japic_jerryscript.h"
#include <stdio.h>
const japic_plugin_t *japic_std_path_plugin(void);
int main(void) { japic_jerryscript_t instance; japic_handle_t exports = JAPIC_INVALID_HANDLE; const japic_plugin_t *plugin = japic_std_path_plugin(); int result = 0, success;
    if (japic_jerryscript_init(&instance) != JAPIC_OK || plugin == NULL || plugin->initialize(&instance.env, &exports) != JAPIC_OK || japic_jerryscript_publish_global(&instance, "japicStdPath", exports) != JAPIC_OK) return 1;
    success = japic_jerryscript_eval_bool(&instance, "japicStdPath.join('a','.', 'b','..','c') === 'a/c'", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.join('', 'a', '', 'b') === 'a/b'", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.normalize('/a//b/../c') === '/a/c'", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.normalize('') === '.' && japicStdPath.normalize('a/../../b') === '../b'", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.basename('/tmp/example.txt') === 'example.txt' && japicStdPath.dirname('/tmp/example.txt') === '/tmp' && japicStdPath.basename('/tmp/example.txt/') === 'example.txt' && japicStdPath.dirname('/tmp/example.txt/') === '/tmp'", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.extname('/tmp/example.txt') === '.txt' && japicStdPath.extname('/tmp/.gitignore') === '' && japicStdPath.extname('/tmp/README') === '' && japicStdPath.isAbsolute('/tmp/example.txt')", &result) == JAPIC_OK && result;
    success = success && japic_jerryscript_eval_bool(&instance, "japicStdPath.resolve('japic-path-test').slice(-15) === 'japic-path-test'", &result) == JAPIC_OK && result;
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env); japic_jerryscript_shutdown(&instance); puts(success ? "[PASS] JerryScript standard path smoke" : "[FAIL] JerryScript standard path smoke"); return success ? 0 : 2; }
