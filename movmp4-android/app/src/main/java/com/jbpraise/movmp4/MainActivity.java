package com.jbpraise.movmp4;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.media.MediaScannerConnection;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import androidx.media3.common.MediaItem;
import androidx.media3.common.MimeTypes;
import androidx.media3.common.PlaybackException;
import androidx.media3.common.Player;
import androidx.media3.common.util.UnstableApi;
import androidx.media3.exoplayer.ExoPlayer;
import androidx.media3.transformer.Composition;
import androidx.media3.transformer.EditedMediaItem;
import androidx.media3.transformer.EditedMediaItemSequence;
import androidx.media3.transformer.ExportException;
import androidx.media3.transformer.ExportResult;
import androidx.media3.transformer.ProgressHolder;
import androidx.media3.transformer.Transformer;
import androidx.media3.ui.PlayerView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

/** Lit les vidéos MOV et les convertit en MP4, sans internet. */
@UnstableApi
public class MainActivity extends Activity {
    enum State { READY, WAITING, WORKING, DONE, FAILED }

    static final String FOLDER = "MOV en MP4";
    static final int ORANGE = 0xFFFF6B4A, INK = 0xFFF3F4F5, DIM = 0xFFA9B0BA, BUTTON = 0xFF30353D;

    final class Item {
        Uri uri, saved;
        String name;
        State state = State.READY;
        TextView status;
        ProgressBar bar;
        Button convert, cancel, remove;
        View row;
    }

    final List<Item> items = new ArrayList<>();
    private final Handler ui = new Handler(Looper.getMainLooper());
    private LinearLayout list;
    private Button all;
    private PlayerView view;
    private ExoPlayer player;
    private Transformer transformer;
    private Item current;
    private boolean resume;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().setStatusBarColor(Color.BLACK);
        getWindow().setNavigationBarColor(0xFF17191C);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(0xFF17191C);

        player = new ExoPlayer.Builder(this).build();
        player.addListener(new Player.Listener() {
            @Override
            public void onPlayerError(PlaybackException e) {
                toast("Ce téléphone ne sait pas lire cette vidéo.");
            }

            @Override
            public void onIsPlayingChanged(boolean playing) {
                screenOn();
            }
        });
        view = new PlayerView(this);
        view.setPlayer(player);
        view.setBackgroundColor(Color.BLACK);
        view.setShowNextButton(false);
        view.setShowPreviousButton(false);
        root.addView(view, new LinearLayout.LayoutParams(-1, 0, 1));

        LinearLayout top = new LinearLayout(this);
        top.setPadding(dp(12), dp(12), dp(12), dp(4));
        Button open = button("Ouvrir des vidéos", ORANGE, 0xFF1D0C07, v -> pick());
        all = button("Tout convertir", BUTTON, INK, v -> {
            for (Item i : items) if (i.state == State.READY) i.state = State.WAITING;
            start();
        });
        top.addView(open, new LinearLayout.LayoutParams(0, dp(48), 1));
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, dp(48), 1);
        p.leftMargin = dp(8);
        top.addView(all, p);
        root.addView(top);

        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(dp(12), 0, dp(12), dp(12));
        ScrollView scroll = new ScrollView(this);
        scroll.addView(list);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        setContentView(root);

        File[] old = getCacheDir().listFiles((d, n) -> n.startsWith("conversion"));
        if (old != null) for (File f : old) f.delete();
        if (Build.VERSION.SDK_INT < 29
                && checkSelfPermission("android.permission.WRITE_EXTERNAL_STORAGE") != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] {"android.permission.WRITE_EXTERNAL_STORAGE"}, 2);
        }
        refresh();
        onNewIntent(getIntent());
    }

    @Override
    protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        if (i != null && i.getData() != null) play(add(i.getData()));
    }

    private void pick() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*")
                .putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"video/*", "application/octet-stream"})
                .putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        try {
            startActivityForResult(i, 1);
        } catch (ActivityNotFoundException e) {
            toast("Aucun gestionnaire de fichiers sur ce téléphone.");
        }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        if (req != 1 || res != RESULT_OK || data == null) return;
        Item first = null;
        ClipData c = data.getClipData();
        if (c != null) {
            for (int i = 0; i < c.getItemCount(); i++) {
                Item it = add(c.getItemAt(i).getUri());
                if (first == null) first = it;
            }
        } else if (data.getData() != null) {
            first = add(data.getData());
        }
        if (first != null) play(first);
    }

    Item add(Uri uri) {
        for (Item i : items) if (i.uri.equals(uri)) return i;
        Item it = new Item();
        it.uri = uri;
        it.name = nameOf(uri);
        items.add(it);

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        row.setPadding(0, dp(12), 0, dp(4));
        TextView name = text(it.name, 16, INK);
        name.setSingleLine();
        name.setEllipsize(TextUtils.TruncateAt.MIDDLE);
        row.addView(name);
        row.addView(it.status = text("", 14, DIM));
        it.bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        row.addView(it.bar);
        LinearLayout actions = new LinearLayout(this);
        actions.setPadding(0, dp(6), 0, 0);
        it.convert = button("Convertir en MP4", BUTTON, INK, v -> {
            it.state = State.WAITING;
            start();
        });
        it.cancel = button("Annuler", BUTTON, INK, v -> cancel(it));
        it.remove = button("Retirer", BUTTON, INK, v -> {
            items.remove(it);
            list.removeView(it.row);
            refresh();
        });
        for (Button x : new Button[] {button("Lire", BUTTON, INK, v -> play(it)), it.convert, it.cancel, it.remove}) {
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-2, dp(44));
            p.rightMargin = dp(8);
            actions.addView(x, p);
        }
        row.addView(actions);
        it.row = row;
        list.addView(row);
        refresh();
        return it;
    }

    private void play(Item it) {
        player.setMediaItem(MediaItem.fromUri(it.uri));
        player.prepare();
        player.play();
    }

    // ---- Conversion, une vidéo à la fois ----

    private void start() {
        if (current == null) {
            for (Item i : items) {
                if (i.state == State.WAITING) {
                    current = i;
                    break;
                }
            }
            if (current != null) {
                current.state = State.WORKING;
                current.bar.setProgress(0);
                player.pause(); // libère le téléphone pour la conversion
                export(current, true);
            }
        }
        refresh();
    }

    /** H.264 + AAC, lisible partout. Une vidéo déjà dans ce format est recopiée sans perte. */
    private void export(Item it, boolean h264) {
        File tmp = new File(getCacheDir(), "conversion.mp4");
        Transformer.Builder b = new Transformer.Builder(this).setAudioMimeType(MimeTypes.AUDIO_AAC);
        if (h264) b.setVideoMimeType(MimeTypes.VIDEO_H264);
        transformer = b.addListener(new Transformer.Listener() {
            @Override
            public void onCompleted(Composition c, ExportResult r) {
                transformer = null;
                it.status.setText("Enregistrement…");
                new Thread(() -> {
                    Uri saved = null;
                    try {
                        saved = save(tmp, it.name);
                    } catch (IOException | RuntimeException e) {
                        android.util.Log.e("movmp4", "enregistrement", e);
                    }
                    tmp.delete();
                    Uri s = saved;
                    ui.post(() -> {
                        it.saved = s;
                        finish(it, s != null ? State.DONE : State.FAILED);
                        if (s == null) it.status.setText("Enregistrement impossible : vérifiez l'espace libre.");
                    });
                }).start();
            }

            @Override
            public void onError(Composition c, ExportResult r, ExportException e) {
                android.util.Log.e("movmp4", "conversion", e);
                transformer = null;
                tmp.delete();
                // Le téléphone ne sait pas réencoder cette image : la garder telle quelle dans un MP4.
                if (h264) export(it, false);
                else finish(it, State.FAILED);
            }
        }).build();
        EditedMediaItem m = new EditedMediaItem.Builder(MediaItem.fromUri(it.uri)).build();
        Composition c = new Composition.Builder(new EditedMediaItemSequence(m))
                .setHdrMode(h264 ? Composition.HDR_MODE_TONE_MAP_HDR_TO_SDR_USING_OPEN_GL : Composition.HDR_MODE_KEEP_HDR)
                .build();
        transformer.start(c, tmp.getPath());
        ui.removeCallbacks(tick);
        ui.post(tick);
    }

    private final Runnable tick = new Runnable() {
        @Override
        public void run() {
            if (transformer == null || current == null) return;
            ProgressHolder h = new ProgressHolder();
            if (transformer.getProgress(h) == Transformer.PROGRESS_STATE_AVAILABLE) {
                current.bar.setProgress(h.progress);
                current.status.setText("Conversion " + h.progress + " % – gardez l'application ouverte");
            }
            ui.postDelayed(this, 300);
        }
    };

    private void finish(Item it, State s) {
        it.state = s;
        current = null;
        start();
    }

    private void cancel(Item it) {
        if (it != current) {
            it.state = State.READY;
            refresh();
        } else if (transformer != null) {
            transformer.cancel();
            transformer = null;
            new File(getCacheDir(), "conversion.mp4").delete();
            finish(it, State.READY);
        }
    }

    private Uri save(File f, String name) throws IOException {
        int dot = name.lastIndexOf('.');
        String base = dot > 0 ? name.substring(0, dot) : name;
        if (Build.VERSION.SDK_INT < 29) {
            File dir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MOVIES), FOLDER);
            dir.mkdirs();
            File out = new File(dir, base + ".mp4");
            for (int i = 1; out.exists(); i++) out = new File(dir, base + " (" + i + ").mp4");
            try (InputStream in = new FileInputStream(f); OutputStream o = new FileOutputStream(out)) {
                copy(in, o);
            } catch (IOException e) {
                out.delete();
                throw e;
            }
            MediaScannerConnection.scanFile(this, new String[] {out.getPath()}, null, null);
            return Uri.fromFile(out);
        }
        ContentValues v = new ContentValues();
        v.put(MediaStore.Video.Media.DISPLAY_NAME, base + ".mp4");
        v.put(MediaStore.Video.Media.MIME_TYPE, "video/mp4");
        v.put(MediaStore.Video.Media.RELATIVE_PATH, Environment.DIRECTORY_MOVIES + "/" + FOLDER);
        v.put(MediaStore.Video.Media.IS_PENDING, 1);
        Uri u = getContentResolver().insert(MediaStore.Video.Media.EXTERNAL_CONTENT_URI, v);
        if (u == null) throw new IOException("MediaStore");
        try (InputStream in = new FileInputStream(f); OutputStream o = getContentResolver().openOutputStream(u)) {
            copy(in, o);
        } catch (IOException e) {
            getContentResolver().delete(u, null, null);
            throw e;
        }
        v.clear();
        v.put(MediaStore.Video.Media.IS_PENDING, 0);
        getContentResolver().update(u, v, null, null);
        return u;
    }

    private static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] b = new byte[1 << 18];
        for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
    }

    // ---- Affichage ----

    private void refresh() {
        boolean ready = false;
        for (Item i : items) {
            ready |= i.state == State.READY;
            boolean busy = i.state == State.WAITING || i.state == State.WORKING;
            i.convert.setVisibility(busy || i.state == State.DONE ? View.GONE : View.VISIBLE);
            i.cancel.setVisibility(busy ? View.VISIBLE : View.GONE);
            i.remove.setVisibility(busy ? View.GONE : View.VISIBLE);
            i.bar.setVisibility(i.state == State.WORKING ? View.VISIBLE : View.GONE);
            switch (i.state) {
                case READY: i.status.setText("Prêt à convertir"); break;
                case WAITING: i.status.setText("En attente"); break;
                case WORKING: i.status.setText("Conversion…"); break;
                case DONE: i.status.setText("Converti : dossier Movies/" + FOLDER + " et Galerie"); break;
                default: i.status.setText("Ce téléphone n'a pas pu convertir cette vidéo.");
            }
        }
        all.setEnabled(ready);
        all.setAlpha(ready ? 1 : .4f);
        screenOn();
    }

    private void screenOn() {
        if (current != null || player.isPlaying()) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    private String nameOf(Uri u) {
        if ("content".equals(u.getScheme())) {
            try (Cursor c = getContentResolver().query(u, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
                if (c != null && c.moveToFirst() && c.getString(0) != null) return c.getString(0);
            } catch (RuntimeException ignored) {
                // nom inconnu : on prend celui de l'adresse
            }
        }
        String s = u.getLastPathSegment();
        return s == null ? "video.mov" : s.substring(s.lastIndexOf('/') + 1);
    }

    private TextView text(String s, int sp, int color) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color);
        return t;
    }

    private Button button(String s, int bg, int fg, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextSize(15);
        b.setTextColor(fg);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setPadding(dp(14), 0, dp(14), 0);
        b.setGravity(Gravity.CENTER);
        b.setStateListAnimator(null);
        GradientDrawable d = new GradientDrawable();
        d.setColor(bg);
        d.setCornerRadius(dp(8));
        b.setBackground(d);
        b.setOnClickListener(l);
        return b;
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private void toast(String s) {
        Toast.makeText(this, s, Toast.LENGTH_LONG).show();
    }

    @Override
    protected void onStop() {
        super.onStop();
        resume = player.getPlayWhenReady();
        player.pause();
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (resume) player.play();
    }

    @Override
    protected void onDestroy() {
        if (transformer != null) transformer.cancel();
        transformer = null;
        ui.removeCallbacksAndMessages(null);
        player.release();
        super.onDestroy();
    }

    long playedMs() {
        return player.getCurrentPosition();
    }
}
