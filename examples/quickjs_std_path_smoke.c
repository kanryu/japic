#include "japic_quickjs.h"

#include <stdio.h>

const japic_plugin_t *japic_std_path_plugin(void);

int main(void)
{
    japic_quickjs_t instance;
    const japic_plugin_t *plugin = japic_std_path_plugin();
    japic_handle_t exports = JAPIC_INVALID_HANDLE;
    int result = 0;
    int success;
    if (japic_quickjs_init(&instance) != JAPIC_OK || plugin == NULL ||
        plugin->initialize(&instance.env, &exports) != JAPIC_OK ||
        japic_quickjs_publish_global(&instance, "japicStdPath", exports) != JAPIC_OK)
        return 1;
    success = japic_quickjs_eval_bool(&instance,
        "japicStdPath.join('a', '.', 'b', '..', 'c') === 'a/c'", &result) == JAPIC_OK && result;
    printf("join: %s\n", success ? "PASS" : "FAIL");
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.join('', 'a', '', 'b') === 'a/b'", &result) == JAPIC_OK && result;
      success = success && check; printf("join-empty-parts: %s\n", check ? "PASS" : "FAIL"); }
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.normalize('/a//b/../c') === '/a/c'", &result) == JAPIC_OK && result;
      success = success && check; printf("normalize: %s\n", check ? "PASS" : "FAIL"); }
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.normalize('') === '.' && "
        "japicStdPath.normalize('a/../../b') === '../b'", &result) == JAPIC_OK && result;
      success = success && check; printf("normalize-boundaries: %s\n", check ? "PASS" : "FAIL"); }
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.basename('/tmp/example.txt') === 'example.txt' && "
        "japicStdPath.dirname('/tmp/example.txt') === '/tmp' && "
        "japicStdPath.basename('/tmp/example.txt/') === 'example.txt' && "
        "japicStdPath.dirname('/tmp/example.txt/') === '/tmp'", &result) == JAPIC_OK && result;
      success = success && check; printf("basename/dirname: %s\n", check ? "PASS" : "FAIL"); }
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.extname('/tmp/example.txt') === '.txt' && "
        "japicStdPath.extname('/tmp/.gitignore') === '' && "
        "japicStdPath.extname('/tmp/README') === '' && "
        "japicStdPath.isAbsolute('/tmp/example.txt') === true", &result) == JAPIC_OK && result;
      success = success && check; printf("extname-dotfiles/isAbsolute: %s\n", check ? "PASS" : "FAIL"); }
    { int check = japic_quickjs_eval_bool(&instance,
        "japicStdPath.resolve('japic-path-test').endsWith('/japic-path-test')", &result) == JAPIC_OK && result;
      success = success && check; printf("resolve: %s\n", check ? "PASS" : "FAIL"); }
    if (plugin->shutdown != NULL) (void)plugin->shutdown(&instance.env);
    japic_quickjs_shutdown(&instance);
    puts(success ? "[PASS] QuickJS standard path smoke" : "[FAIL] QuickJS standard path smoke");
    return success ? 0 : 2;
}
