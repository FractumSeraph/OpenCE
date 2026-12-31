// SPDX-License-Identifier: GPL-3.0-or-later
package com.halo.decomp;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.WindowManager;
import android.widget.Toast;

import java.io.File;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * (this fork) Halo 2's, Halo 3's and Halo 3: ODST's files from this fork's
 * own site, which needs no Steam account (MapsDownloader's titleFiles): the
 * dialogs that offer them, ask first with the size and show the download.
 * One for every place that has them, each beside its Steam download where it
 * has one: the first screen, the Play list and its "bloodgulch.map needed"
 * (LauncherActivity), the import (MapImporter), the touch controls' Options
 * and the Delta Guide's WORKSHOP (HaloActivity.chooseTitleDownload,
 * android64_steam_secret.c). Only the native 64-bit app has these modes.
 * Nothing starts by itself: they are gigabytes.
 */
final class TitleDownloads {
    static final String LABEL = "Download Halo 2, Halo 3 or ODST";

    /** a download that fails is tried again this often in a row without a byte more, waiting longer each time */
    private static final int TRIES = 5;
    private static final long WAIT = 3000;

    private static final String[] SETS = { MapsDownloader.HALO2, MapsDownloader.HALO3, MapsDownloader.ODST };

    private TitleDownloads() {
    }

    /** whether there is a set to offer: this app plays them, and one isn't here */
    static boolean offered(File dataRoot) {
        if (dataRoot == null || !Halo2Files.nativeApp())
            return false;
        for (String set : SETS) {
            if (!MapsDownloader.haveTitle(dataRoot, set))
                return true;
        }
        return false;
    }

    private static String shownName(String set) {
        return MapsDownloader.titleName(set) + (set.equals(MapsDownloader.ODST) ? " (Alpha)"
            : set.equals(MapsDownloader.KIT_SET) ? "" : " (Beta)");
    }

    /** which of the three, then start; done (may be null) runs once the player is through, downloaded or not */
    static void choose(Activity activity, Runnable done) {
        File dataRoot = activity.getExternalFilesDir(null);
        if (dataRoot == null || !Halo2Files.nativeApp()) {
            run(done);
            return;
        }
        String[] names = new String[SETS.length];
        for (int index = 0; index < names.length; index++)
            names[index] = shownName(SETS[index]) + (MapsDownloader.haveTitle(dataRoot, SETS[index]) ? " - here" : "");
        new AlertDialog.Builder(activity).setTitle("Download, without Steam")
            .setItems(names, (dialog, which) -> start(activity, SETS[which], done))
            .setNegativeButton("Cancel", (dialog, which) -> run(done))
            .setOnCancelListener(dialog -> run(done))
            .show();
    }

    /** one set (or MapsDownloader.KIT_SET, bloodgulch.map alone): its size asked of the site, then the player */
    static void start(Activity activity, String set, Runnable done) {
        File dataRoot = activity.getExternalFilesDir(null);
        if (dataRoot == null) {
            run(done);
            return;
        }
        String title = MapsDownloader.titleName(set);
        if (MapsDownloader.haveTitle(dataRoot, set)) {
            // (in the game: to the Play list, which has it)
            if (activity instanceof HaloActivity)
                ((HaloActivity) activity).changeGame();
            else
                say(activity, title + " is here.");
            run(done);
            return;
        }
        say(activity, "Asking for " + title + "'s files...");
        new Thread(() -> {
            List<String[]> files;
            try {
                files = MapsDownloader.titleFiles(dataRoot, set);
            } catch (Exception e) {
                activity.runOnUiThread(() -> {
                    say(activity, "The list of files did not come: " + e.getMessage());
                    run(done);
                });
                return;
            }
            long missing = MapsDownloader.titleMissing(dataRoot, files);
            activity.runOnUiThread(() -> {
                if (activity.isFinishing())
                    return;
                if (files.isEmpty()) {
                    say(activity, title + "'s files are not offered now.");
                    run(done);
                    return;
                }
                String size = missing >= 100000000L ? String.format(Locale.ROOT, "%.2f GB", missing / 1e9)
                    : String.format(Locale.ROOT, "%d MB", (missing + 999999L) / 1000000L);
                new AlertDialog.Builder(activity)
                    .setTitle(shownName(set))
                    .setMessage("Download " + title + (set.equals(MapsDownloader.KIT_SET) ? "" : "'s files") + ": " + size
                        + ". Use Wi-Fi. " + (activity instanceof HaloActivity ? "You can play on while they download. "
                            : "Keep this screen open. ") + "A download that stops goes on the next time.")
                    .setNegativeButton("Cancel", (dialog, which) -> run(done))
                    .setPositiveButton("Download", (dialog, which) -> download(activity, dataRoot, set, files, done))
                    .setOnCancelListener(dialog -> run(done))
                    .show();
            });
        }, "title-list").start();
    }

    private static void download(Activity activity, File dataRoot, String set, List<String[]> files, Runnable done) {
        String title = MapsDownloader.titleName(set);
        // (in the game it goes on out of sight; outside it, this screen is all that keeps the app going)
        boolean game = activity instanceof HaloActivity;
        Thread[] thread = new Thread[1];
        AtomicBoolean stop = new AtomicBoolean();
        AlertDialog.Builder builder = new AlertDialog.Builder(activity)
            .setTitle("Downloading " + title)
            .setMessage("Starting...")
            .setNegativeButton("Stop", (stopped, which) -> {
                stop.set(true);
                thread[0].interrupt();
            });
        if (game)
            builder.setPositiveButton("Hide", null);
        AlertDialog dialog = builder.create();
        dialog.setCancelable(game);
        dialog.setCanceledOnTouchOutside(false);
        if (!game)
            activity.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        thread[0] = new Thread(() -> {
            String said;
            boolean failed = false;
            try {
                patiently(dataRoot, files, stop, (text, permille) -> activity.runOnUiThread(() -> dialog.setMessage(text)));
                said = title + " is downloaded" + (game ? ": Options, then Change game, plays it." : ".");
            } catch (InterruptedException e) {
                said = title + "'s download stopped. It goes on from here the next time.";
            } catch (MapsDownloader.NoRoomException e) {
                said = title + " was not downloaded: " + e.getMessage() + ".";
                failed = true;
            } catch (Exception e) {
                said = "Downloading " + title + " failed: " + e.getMessage() + ". It goes on from here the next time.";
                failed = true;
            }
            String result = said;
            boolean stays = failed;
            activity.runOnUiThread(() -> {
                if (!activity.isFinishing() && !activity.isDestroyed())
                    dialog.dismiss();
                if (!game)
                    activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                // (why it failed stays on screen until it has been read)
                if (stays && !activity.isFinishing() && !activity.isDestroyed())
                    new AlertDialog.Builder(activity).setTitle(title).setMessage(result)
                        .setPositiveButton("OK", null).show();
                else
                    say(activity, result);
                run(done);
            });
        }, "title-files");
        dialog.show();
        thread[0].start();
    }

    /** the download, gone on with after a network's hiccup (a phone's: Wi-Fi to mobile and back) */
    static void patiently(File dataRoot, List<String[]> files, AtomicBoolean stop, MapsDownloader.Progress progress)
            throws Exception {
        long missing = MapsDownloader.titleMissing(dataRoot, files);
        for (int failed = 0; ; ) {
            try {
                MapsDownloader.downloadTitle(dataRoot, files, (text, permille) -> {
                    progress.report(text, permille);
                    // (downloadTitle looks for the interrupt after each report)
                    if (stop.get())
                        Thread.currentThread().interrupt();
                });
                return;
            } catch (MapsDownloader.NoRoomException e) {
                throw e;
            } catch (java.io.IOException e) {
                // (the player's Stop: Android's network code takes the interrupt and
                // says a read failed, so the player's word is kept apart from it)
                if (stop.get() || Thread.interrupted())
                    throw new InterruptedException();
                long left = MapsDownloader.titleMissing(dataRoot, files);
                failed = left < missing ? 1 : failed + 1;
                missing = left;
                if (failed >= TRIES)
                    throw e;
                progress.report("The connection was lost (" + e.getMessage() + "). Trying again...", -1);
                Thread.sleep(WAIT * failed);
            }
        }
    }

    private static void say(Activity activity, String text) {
        Toast.makeText(activity, text, Toast.LENGTH_LONG).show();
    }

    private static void run(Runnable done) {
        if (done != null)
            done.run();
    }
}
