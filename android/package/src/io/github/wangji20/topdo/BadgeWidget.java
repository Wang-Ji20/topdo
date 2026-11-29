package io.github.wangji20.topdo;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.widget.RemoteViews;

// The home-screen badge: the two lines the app last handed over with show(), kept in
// SharedPreferences, so the widget never reads todo.txt. A tap opens the app. See
// docs/design/phone.md, "The home-screen widget".
public final class BadgeWidget extends AppWidgetProvider {
    private static final String LINES = "badge";

    // Keeps the lines and redraws every badge on the home screen; the app calls it from homebadge.cpp.
    public static void show(Context context, String title, String detail) {
        context.getSharedPreferences(LINES, Context.MODE_PRIVATE)
            .edit()
            .putString("title", title)
            .putString("detail", detail)
            .apply();
        AppWidgetManager manager = AppWidgetManager.getInstance(context);
        int[] badges = manager.getAppWidgetIds(new ComponentName(context, BadgeWidget.class));
        manager.updateAppWidget(badges, views(context));
    }

    @Override
    public void onUpdate(Context context, AppWidgetManager manager, int[] badges) {
        manager.updateAppWidget(badges, views(context));
    }

    private static RemoteViews views(Context context) {
        SharedPreferences lines = context.getSharedPreferences(LINES, Context.MODE_PRIVATE);
        RemoteViews views = new RemoteViews(context.getPackageName(), R.layout.badge_widget);
        views.setTextViewText(R.id.title, lines.getString("title", "topdo"));
        views.setTextViewText(R.id.detail, lines.getString("detail", "open the app once"));
        Intent open = context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        PendingIntent tap = PendingIntent.getActivity(
            context, 0, open, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        views.setOnClickPendingIntent(R.id.badge, tap);
        return views;
    }
}
