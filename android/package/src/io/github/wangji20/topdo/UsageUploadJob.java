package io.github.wangji20.topdo;

import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;
import android.content.SharedPreferences;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.List;
import java.util.Locale;

// Periodically uploads today's and yesterday's phone usage to the topdo sync server as
// phone/YYYY-MM-DD.txt, so desktop wrap-up has the phone's day without opening the app.
// See docs/design/phone.md, "Syncing phone activity to the desktop".
public final class UsageUploadJob extends JobService {
    private static final int JOB_ID = 20261130;
    private static final long INTERVAL_MS = 2L * 60 * 60 * 1000; // 2 hours
    private static final long LEAD_MS = 60L * 60 * 1000;
    private static final long MIN_SPAN_MS = 30L * 1000;
    private static final long MERGE_GAP_MS = 60L * 1000;
    private static final String PREFS = "topdo_upload";
    private static final String KEY_SERVER = "server";
    private static final String KEY_TOKEN = "token";

    public static void schedule(Context context, String server, String token) {
        if (server == null || server.isEmpty() || token == null || token.isEmpty()) {
            return;
        }
        SharedPreferences prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        prefs.edit().putString(KEY_SERVER, server).putString(KEY_TOKEN, token).apply();

        JobScheduler scheduler = context.getSystemService(JobScheduler.class);
        if (scheduler == null) {
            return;
        }
        ComponentName service = new ComponentName(context, UsageUploadJob.class);
        JobInfo job = new JobInfo.Builder(JOB_ID, service)
            .setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY)
            .setPeriodic(INTERVAL_MS)
            .setPersisted(true)
            .build();
        scheduler.schedule(job);
    }

    @Override
    public boolean onStartJob(JobParameters params) {
        new Thread(() -> {
            try {
                uploadRecentDays();
            } catch (Exception ignored) {
                // Next scheduled run will retry.
            } finally {
                jobFinished(params, false);
            }
        }).start();
        return true;
    }

    @Override
    public boolean onStopJob(JobParameters params) {
        return true;
    }

    private void uploadRecentDays() {
        if (!UsageReader.allowed(this)) {
            return;
        }
        SharedPreferences prefs = getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        String server = prefs.getString(KEY_SERVER, "");
        String token = prefs.getString(KEY_TOKEN, "");
        if (server.isEmpty() || token.isEmpty()) {
            return;
        }
        if (!server.endsWith("/")) {
            server += "/";
        }
        long now = System.currentTimeMillis();
        Calendar cal = Calendar.getInstance();
        cal.set(Calendar.HOUR_OF_DAY, 0);
        cal.set(Calendar.MINUTE, 0);
        cal.set(Calendar.SECOND, 0);
        cal.set(Calendar.MILLISECOND, 0);
        SimpleDateFormat iso = new SimpleDateFormat("yyyy-MM-dd", Locale.US);

        for (int offset = 0; offset <= 1; ++offset) {
            Calendar day = (Calendar) cal.clone();
            day.add(Calendar.DAY_OF_MONTH, -offset);
            long dayStart = day.getTimeInMillis();
            day.add(Calendar.DAY_OF_MONTH, 1);
            long dayEnd = day.getTimeInMillis();
            long queryEnd = Math.min(dayEnd, now);
            String rows = UsageReader.rows(this, dayStart - LEAD_MS, queryEnd);
            String rendered = renderDay(rows, dayStart, dayEnd, queryEnd);
            if (!rendered.isEmpty()) {
                String path = "phone/" + iso.format(dayStart) + ".txt";
                uploadFile(server + path, token, rendered);
            }
        }
    }

    private static final class Span {
        long start;
        long end;
        String app;
    }

    private static String renderDay(String rows, long dayStart, long dayEnd, long now) {
        List<Span> raw = new ArrayList<>();
        Span inFront = null;
        for (String line : rows.split("\n")) {
            if (line.isEmpty()) {
                continue;
            }
            String[] fields = line.split("\t", 3);
            if (fields.length < 2) {
                continue;
            }
            long ts;
            try {
                ts = Long.parseLong(fields[0]);
            } catch (NumberFormatException e) {
                continue;
            }
            String kind = fields[1];
            String app = fields.length >= 3 ? fields[2].replace('.', '\u2024').trim() : "";
            if ("front".equals(kind)) {
                if (inFront != null && inFront.start < ts) {
                    inFront.end = ts;
                    raw.add(inFront);
                }
                inFront = new Span();
                inFront.start = ts;
                inFront.app = app;
            } else if ("back".equals(kind)) {
                if (inFront != null && inFront.app.equals(app) && inFront.start < ts) {
                    inFront.end = ts;
                    raw.add(inFront);
                    inFront = null;
                }
            } else if ("off".equals(kind)) {
                if (inFront != null && inFront.start < ts) {
                    inFront.end = ts;
                    raw.add(inFront);
                }
                inFront = null;
            }
        }
        if (inFront != null && inFront.start < now) {
            inFront.end = now;
            raw.add(inFront);
        }

        List<Span> merged = new ArrayList<>();
        for (Span s : raw) {
            long start = Math.max(s.start, dayStart);
            long end = Math.min(s.end, dayEnd);
            if (start >= end || s.app == null || s.app.isEmpty()) {
                continue;
            }
            if (!merged.isEmpty()) {
                Span last = merged.get(merged.size() - 1);
                if (last.app.equals(s.app) && start - last.end <= MERGE_GAP_MS) {
                    last.end = Math.max(last.end, end);
                    continue;
                }
            }
            Span clamped = new Span();
            clamped.start = start;
            clamped.end = end;
            clamped.app = s.app;
            merged.add(clamped);
        }

        StringBuilder out = new StringBuilder();
        for (Span s : merged) {
            if (s.end - s.start < MIN_SPAN_MS) {
                continue;
            }
            int startMin = (int) ((s.start - dayStart) / 60000L);
            int endMin = Math.max(startMin + 1, (int) ((s.end - dayStart + 30000L) / 60000L));
            endMin = Math.min(endMin, 1440);
            out.append(formatMin(startMin)).append('-').append(formatMin(endMin))
                .append(' ').append(s.app).append('\n');
        }
        return out.toString();
    }

    private static String formatMin(int minute) {
        if (minute >= 1440) {
            return "24:00";
        }
        return String.format(Locale.US, "%02d:%02d", minute / 60, minute % 60);
    }

    private static void uploadFile(String urlString, String token, String body) {
        try {
            URL url = new URL(urlString);
            HttpURLConnection get = (HttpURLConnection) url.openConnection();
            get.setRequestMethod("GET");
            get.setConnectTimeout(15000);
            get.setReadTimeout(15000);
            get.setRequestProperty("Authorization", "Bearer " + token);
            int status = get.getResponseCode();
            String etag = get.getHeaderField("ETag");
            String existing = status == 200 ? readAll(get.getInputStream()) : "";
            get.disconnect();
            if (status == 200 && body.equals(existing)) {
                return;
            }
            if (status != 200 && status != 404) {
                return;
            }

            HttpURLConnection put = (HttpURLConnection) url.openConnection();
            put.setRequestMethod("PUT");
            put.setDoOutput(true);
            put.setConnectTimeout(15000);
            put.setReadTimeout(15000);
            put.setRequestProperty("Authorization", "Bearer " + token);
            put.setRequestProperty("Content-Type", "text/plain; charset=utf-8");
            if (status == 200 && etag != null) {
                put.setRequestProperty("If-Match", etag);
            } else {
                put.setRequestProperty("If-None-Match", "*");
            }
            byte[] bytes = body.getBytes(StandardCharsets.UTF_8);
            try (OutputStream os = put.getOutputStream()) {
                os.write(bytes);
            }
            put.getResponseCode();
            put.disconnect();
        } catch (Exception ignored) {
            // Network errors are retried on the next job run.
        }
    }

    private static String readAll(InputStream in) throws Exception {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[4096];
        int n;
        while ((n = in.read(buf)) >= 0) {
            out.write(buf, 0, n);
        }
        return out.toString(StandardCharsets.UTF_8.name());
    }
}
