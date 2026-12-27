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
import androidx.media3.common.C;
import androidx.media3.common.PlaybackException;
import androidx.media3.common.Player;
import androidx.media3.common.Tracks;
import androidx.media3.common.util.UnstableApi;
import androidx.media3.exoplayer.ExoPlayer;
import androidx.media3.ui.PlayerView;

import com.antonkarpenko.ffmpegkit.FFmpegKit;
import com.antonkarpenko.ffmpegkit.FFmpegKitConfig;
import com.antonkarpenko.ffmpegkit.FFmpegSession;
import com.antonkarpenko.ffmpegkit.FFprobeKit;
import com.antonkarpenko.ffmpegkit.MediaInformation;
import com.antonkarpenko.ffmpegkit.ReturnCode;
import com.antonkarpenko.ffmpegkit.StreamInformation;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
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
        Button play, convert, cancel, remove;
        View row;
    }

    final List<Item> items = new ArrayList<>();
    private final Handler ui = new Handler(Looper.getMainLooper());
    private LinearLayout list;
    private Button all;
    private PlayerView view;
    private ExoPlayer player;
    private FFmpegSession session;
    private boolean stopping;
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
                unreadable();
            }

            @Override
            public void onTracksChanged(Tracks t) {
                // Image dans un format inconnu du téléphone : il ne jouerait que le son.
                if (t.containsType(C.TRACK_TYPE_VIDEO) && !t.isTypeSupported(C.TRACK_TYPE_VIDEO)) {
                    player.stop();
                    unreadable();
                }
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
        it.play = button("Lire", BUTTON, INK, v -> play(it));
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
        for (Button x : new Button[] {it.play, it.convert, it.cancel, it.remove}) {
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

    private void unreadable() {
        toast("Ce téléphone ne sait pas lire cette vidéo telle quelle : touchez « Convertir en MP4 ».");
    }

    /** Lit le MP4 si la vidéo a déjà été convertie, sinon l'original. */
    private void play(Item it) {
        player.setMediaItem(MediaItem.fromUri(it.saved != null ? it.saved : it.uri));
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
                export(current);
            }
        }
        refresh();
    }

    /** H.264 + AAC, lisible partout. Une vidéo déjà dans ce format est recopiée sans perte. */
    private void export(Item it) {
        stopping = false;
        File tmp = new File(getCacheDir(), "conversion.mp4");
        new Thread(() -> {
            MediaInformation info = FFprobeKit.getMediaInformation(input(it.uri)).getMediaInformation();
            List<String> args = info == null ? null : args(info, input(it.uri), tmp.getPath());
            ui.post(() -> {
                if (it != current) return;
                if (args == null || stopping) {
                    finish(it, stopping ? State.READY : State.FAILED);
                    return;
                }
                double seconds = seconds(info);
                session = FFmpegKit.executeWithArgumentsAsync(args.toArray(new String[0]),
                        done -> ended(it, tmp, done), null, stats -> {
                            double t = stats.getTime();
                            int p = seconds > 0 ? (int) Math.max(0, Math.min(100, t / 10 / seconds)) : 0;
                            ui.post(() -> {
                                if (it != current || it.state != State.WORKING) return;
                                it.bar.setProgress(p);
                                it.status.setText("Conversion " + p + " % – gardez l'application ouverte");
                            });
                        });
            });
        }).start();
    }

    /** Fin de FFmpeg (hors du fil d'affichage). */
    private void ended(Item it, File tmp, FFmpegSession done) {
        Uri saved = null;
        boolean ok = ReturnCode.isSuccess(done.getReturnCode());
        if (ok) {
            ui.post(() -> it.status.setText("Enregistrement…"));
            try {
                saved = save(tmp, it.name);
            } catch (IOException | RuntimeException e) {
                android.util.Log.e("movmp4", "enregistrement", e);
            }
        } else {
            android.util.Log.e("movmp4", "conversion : " + done.getOutput());
        }
        tmp.delete();
        Uri s = saved;
        ui.post(() -> {
            session = null;
            it.saved = s;
            finish(it, s != null ? State.DONE : ReturnCode.isCancel(done.getReturnCode()) ? State.READY : State.FAILED);
            if (ok && s == null) it.status.setText("Enregistrement impossible : vérifiez l'espace libre.");
        });
    }

    /** Adresse lisible par FFmpeg ; à redemander pour chaque ouverture. */
    private String input(Uri u) {
        return "content".equals(u.getScheme()) ? FFmpegKitConfig.getSafParameterForRead(this, u) : u.getPath();
    }

    private static double seconds(MediaInformation i) {
        try {
            return Double.parseDouble(i.getDuration());
        } catch (RuntimeException e) {
            return 0;
        }
    }

    /** Commande FFmpeg, ou null s'il n'y a pas d'image. */
    private static List<String> args(MediaInformation info, String src, String dst) {
        StreamInformation video = null, audio = null;
        for (StreamInformation s : info.getStreams()) {
            if (video == null && "video".equals(s.getType())) video = s;
            if (audio == null && "audio".equals(s.getType())) audio = s;
        }
        if (video == null) return null;
        String pix = video.getStringProperty("pix_fmt"), trc = video.getStringProperty("color_transfer");
        List<String> a = new ArrayList<>(Arrays.asList("-hide_banner", "-nostdin", "-y", "-i", src,
                "-map", "0:V:0", "-map", "0:a:0?", "-map_metadata", "0"));
        if ("h264".equals(video.getCodec()) && ("yuv420p".equals(pix) || "yuvj420p".equals(pix))) {
            Collections.addAll(a, "-c:v", "copy");
        } else {
            // 1080p au plus : bien plus rapide, et lisible par tous les téléphones.
            String f = "scale=w='if(gt(iw,ih),min(1920,iw),min(1080,iw))':h='if(gt(iw,ih),min(1080,ih),min(1920,ih))'"
                    + ":force_original_aspect_ratio=decrease:force_divisible_by=2";
            // HDR de l'iPhone ramené à des couleurs normales.
            if ("arib-std-b67".equals(trc) || "smpte2084".equals(trc)) {
                f += ",zscale=t=linear:npl=100,format=gbrpf32le,zscale=p=bt709,tonemap=hable:desat=0"
                        + ",zscale=t=bt709:m=bt709:r=tv";
            }
            Collections.addAll(a, "-vf", f + ",format=yuv420p", "-c:v", "libx264", "-preset", "superfast", "-crf", "20");
        }
        if (audio != null && "aac".equals(audio.getCodec())) Collections.addAll(a, "-c:a", "copy");
        else Collections.addAll(a, "-c:a", "aac", "-b:a", "192k");
        Collections.addAll(a, "-movflags", "+faststart", dst);
        return a;
    }

    private void finish(Item it, State s) {
        it.state = s;
        current = null;
        start();
    }

    private void cancel(Item it) {
        if (it != current) {
            it.state = State.READY;
            refresh();
        } else {
            stopping = true;
            if (session != null) FFmpegKit.cancel(session.getSessionId());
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
        if (session != null) FFmpegKit.cancel(session.getSessionId());
        ui.removeCallbacksAndMessages(null);
        player.release();
        super.onDestroy();
    }

    long playedMs() {
        return player.getCurrentPosition();
    }
}
