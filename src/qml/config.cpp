#include "config.h"

#include "store.h"

namespace topdo {

Config::Config(QObject *parent) : QObject(parent), m_theme(configuredTheme(defaultConfigFile())) {}

} // namespace topdo
