package com.jbpraise.movmp4;

import static org.junit.Assert.*;

import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.net.Uri;
import android.os.SystemClock;

import androidx.test.core.app.ActivityScenario;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.HashSet;
import java.util.Set;
import java.util.concurrent.atomic.AtomicReference;

/** Ouvre, lit et convertit de vrais MOV dans l'application. */
@RunWith(AndroidJUnit4.class)
public class ConvertTest {
    private void run(String asset) throws Exception {
        Context app = InstrumentationRegistry.getInstrumentation().getTargetContext();
        File f = new File(app.getCacheDir(), asset);
        try (InputStream in = InstrumentationRegistry.getInstrumentation().getContext().getAssets().open(asset);
                FileOutputStream out = new FileOutputStream(f)) {
            byte[] b = new byte[65536];
            for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
        }
        Intent i = new Intent(app, MainActivity.class).setData(Uri.fromFile(f));
        try (ActivityScenario<MainActivity> s = ActivityScenario.launch(i)) {
            long[] ms = {0};
            for (int k = 0; k < 60 && ms[0] < 500; k++) {
                SystemClock.sleep(250);
                s.onActivity(a -> ms[0] = a.playedMs());
            }
            assertTrue("la lecture n'avance pas", ms[0] >= 500);
            s.onActivity(a -> assertTrue(a.items.get(0).convert.performClick()));
            AtomicReference<MainActivity.State> st = new AtomicReference<>();
            AtomicReference<Uri> saved = new AtomicReference<>();
            for (int k = 0; k < 240; k++) {
                SystemClock.sleep(250);
                s.onActivity(a -> {
                    st.set(a.items.get(0).state);
                    saved.set(a.items.get(0).saved);
                });
                if (st.get() == MainActivity.State.DONE || st.get() == MainActivity.State.FAILED) break;
            }
            Bitmap shot = InstrumentationRegistry.getInstrumentation().getUiAutomation().takeScreenshot();
            try (FileOutputStream o = new FileOutputStream(new File(app.getExternalFilesDir(null), asset + ".png"))) {
                shot.compress(Bitmap.CompressFormat.PNG, 90, o);
            }
            assertEquals(MainActivity.State.DONE, st.get());
            MediaExtractor x = new MediaExtractor();
            x.setDataSource(app, saved.get(), null);
            Set<String> types = new HashSet<>();
            for (int k = 0; k < x.getTrackCount(); k++) {
                MediaFormat m = x.getTrackFormat(k);
                types.add(m.getString(MediaFormat.KEY_MIME));
                assertTrue("durée", m.getLong(MediaFormat.KEY_DURATION) > 2_500_000);
            }
            x.release();
            assertEquals(Set.of("video/avc", "audio/mp4a-latm"), types);
        }
    }

    @Test public void h264() throws Exception { run("h264.mov"); }
    @Test public void pcm() throws Exception { run("pcm.mov"); }
    @Test public void hevc() throws Exception { run("hevc.mov"); }
}
