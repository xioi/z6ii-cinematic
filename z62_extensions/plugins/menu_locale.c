/* SPDX-License-Identifier: MIT */
#include "plugin.h"
#include "feature_labels.h"

Z62_PLUGIN_INSTALL(menu_locale)
{
    (void)api;
    z62_labels_install();
    return 0u;
}
