#pragma once

#include <QtGlobal>

// Where the models learn how the day went: ActivityWatch's server on the desktop, Android's usage
// records on the phone. Both offer fetch(), spans(), day(), reachable() and changed(). See
// docs/design/activity.md and docs/design/phone.md, "Activity".
#ifdef Q_OS_ANDROID
#include "androidusage.h"
#else
#include "activitywatch.h"
#endif

namespace topdo {

#ifdef Q_OS_ANDROID
using ActivitySource = AndroidUsage;
#else
using ActivitySource = ActivityWatch;
#endif

} // namespace topdo
