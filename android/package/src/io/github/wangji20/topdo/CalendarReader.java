package io.github.wangji20.topdo;

import android.content.ContentUris;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.provider.CalendarContract.Instances;

// Reads the events of Android's visible calendars for topdo's today column, recurrences expanded,
// as text: a line per event, its fields split by tabs, which calendarRows() in src/calendar/day.h
// reads. See docs/design/phone.md, "The calendar".
public final class CalendarReader {
    private static final String[] COLUMNS = {
        Instances.TITLE, Instances.BEGIN, Instances.END, Instances.ALL_DAY,
        Instances.EVENT_LOCATION, Instances.CALENDAR_DISPLAY_NAME, Instances.DISPLAY_COLOR,
    };

    private CalendarReader() {}

    // The events from `from` up to `to`, in milliseconds since 1970; empty without the permission.
    public static String rows(Context context, long from, long to) {
        Uri.Builder range = Instances.CONTENT_URI.buildUpon();
        ContentUris.appendId(range, from);
        ContentUris.appendId(range, to);
        StringBuilder rows = new StringBuilder();
        try (Cursor cursor = context.getContentResolver().query(
                 range.build(), COLUMNS, Instances.VISIBLE + " = 1", null, null)) {
            while (cursor != null && cursor.moveToNext()) {
                rows.append(field(cursor.getString(0))).append('\t')
                    .append(cursor.getLong(1)).append('\t')
                    .append(cursor.getLong(2)).append('\t')
                    .append(cursor.getInt(3) == 1 ? "1" : "0").append('\t')
                    .append(field(cursor.getString(4))).append('\t')
                    .append(field(cursor.getString(5))).append('\t')
                    .append(cursor.isNull(6) ? "" : String.format("#%06x", cursor.getInt(6) & 0xffffff))
                    .append('\n');
            }
        } catch (SecurityException noPermission) {
            return "";
        }
        return rows.toString();
    }

    // A field without the tabs and line breaks that separate the fields and lines.
    private static String field(String text) {
        return text == null ? "" : text.replace('\t', ' ').replace('\n', ' ');
    }
}
