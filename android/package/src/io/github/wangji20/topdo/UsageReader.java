package io.github.wangji20.topdo;

import android.app.AppOpsManager;
import android.app.usage.UsageEvents;
import android.app.usage.UsageStatsManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Process;
import android.provider.Settings;

import java.util.HashMap;
import java.util.Map;

// Reads Android's usage records for topdo's today column: which app came to the front and left
// it, and when the screen turned off. Writes them as text, a line per record, fields split by
// tabs, which usageSpans() in src/activity/activity.h reads. See docs/design/phone.md, "Activity".
public final class UsageReader {
    private UsageReader() {}

    // Whether the user granted topdo usage access in Android's settings.
    public static boolean allowed(Context context) {
        AppOpsManager appOps = context.getSystemService(AppOpsManager.class);
        // checkOpNoThrow, not its successor: that one needs Android 10.
        @SuppressWarnings("deprecation")
        int mode = appOps.checkOpNoThrow(
            AppOpsManager.OPSTR_GET_USAGE_STATS, Process.myUid(), context.getPackageName());
        return mode == AppOpsManager.MODE_ALLOWED;
    }

    // Opens Android's usage access settings: Android offers no dialog for this permission.
    public static void openSettings(Context context) {
        Intent intent = new Intent(Settings.ACTION_USAGE_ACCESS_SETTINGS);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        context.startActivity(intent);
    }

    // The records from `from` up to `to`, in milliseconds since 1970, in time order.
    public static String rows(Context context, long from, long to) {
        UsageStatsManager usage = context.getSystemService(UsageStatsManager.class);
        UsageEvents events = usage.queryEvents(from, to);
        Map<String, String> names = new HashMap<>();
        UsageEvents.Event event = new UsageEvents.Event();
        StringBuilder rows = new StringBuilder();
        while (events.getNextEvent(event)) {
            String kind = kind(event.getEventType());
            if (kind == null) {
                continue;
            }
            rows.append(event.getTimeStamp()).append('\t').append(kind);
            if (!kind.equals("off")) {
                String name = names.computeIfAbsent(
                    event.getPackageName(), pkg -> name(context.getPackageManager(), pkg));
                rows.append('\t').append(name);
            }
            rows.append('\n');
        }
        return rows.toString();
    }

    private static String kind(int type) {
        switch (type) {
            case UsageEvents.Event.ACTIVITY_RESUMED:
                return "front";
            case UsageEvents.Event.ACTIVITY_PAUSED:
                return "back";
            case UsageEvents.Event.SCREEN_NON_INTERACTIVE:
                return "off";
            default:
                return null;
        }
    }

    // The app's name as the home screen shows it, or its package if topdo can't see the app.
    private static String name(PackageManager packages, String pkg) {
        try {
            CharSequence label = packages.getApplicationLabel(packages.getApplicationInfo(pkg, 0));
            return label.toString().replace('\t', ' ').replace('\n', ' ');
        } catch (PackageManager.NameNotFoundException hidden) {
            return pkg;
        }
    }
}
