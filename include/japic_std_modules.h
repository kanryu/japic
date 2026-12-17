#ifndef JAPIC_STD_MODULES_H
#define JAPIC_STD_MODULES_H

#include "japic.h"

#ifdef __cplusplus
extern "C" {
#endif

const japic_plugin_t *japic_std_fs_plugin(void);
const japic_plugin_t *japic_std_path_plugin(void);
const japic_plugin_t *japic_std_net_plugin(void);
const japic_plugin_t *japic_std_env_plugin(void);
const japic_plugin_t *japic_std_base64_plugin(void);
const japic_plugin_t *japic_std_process_plugin(void);
const japic_plugin_t *japic_std_time_plugin(void);
const japic_plugin_t *japic_std_encoding_plugin(void);

#ifdef __cplusplus
}
#endif

#endif
