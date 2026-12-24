package dev.jui.platform;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.text.Editable;
import android.text.InputType;
import android.text.Selection;
import android.text.TextUtils;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsetsController;
import android.view.accessibility.AccessibilityNodeProvider;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

public final class JuiInput extends View {
    static final int COMMIT = 1;
    static final int PREEDIT = 2;
    static final int DELETE_SURROUNDING = 3;
    static final int SELECTION = 4;
    static final int COMPOSE_REGION = 5;
    static final int KEY_DOWN = 6;
    static final int KEY_UP = 7;

    private static final int MASKED = 1;
    private static final int LOCKED = 6;
    private static final int NUMBER = 8;
    private static final int DATE = 32;
    private static final int TIME = 64;
    private static final int LINES = 128;
    private static final int NONE = -1;
    private static final int HEADER = 36;
    private static final int TEXT_BYTES = 4352;
    private static final char HIDDEN = '*';
    private static int sent;

    private final InputMethodManager manager;
    private final JuiAccess access;
    private final Editable mirror = Editable.Factory.getInstance().newEditable("");
    private JuiConnection connection;
    private byte[] held;
    private int accepted;
    private int typed;
    private int field = NONE;
    private int flags;
    private int[] told = {NONE, NONE, NONE, NONE};

    static native void deliver(int[] numbers, byte[] text);

    static native boolean act(int node, int action);

    private JuiInput(Activity activity) {
        super(activity);
        manager = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
        setFocusable(true);
        setFocusableInTouchMode(true);
        access = new JuiAccess(this);
    }

    public static JuiInput attach(Activity activity) {
        JuiInput input = new JuiInput(activity);
        int whole = ViewGroup.LayoutParams.MATCH_PARENT;
        activity.addContentView(input, new ViewGroup.LayoutParams(whole, whole));
        lightBars(activity.getWindow().getDecorView());
        return input;
    }

    private static void lightBars(View decor) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            int light = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
            decor.getWindowInsetsController().setSystemBarsAppearance(light, light);
        } else {
            lightBarsBefore30(decor);
        }
    }

    @SuppressWarnings("deprecation")
    private static void lightBarsBefore30(View decor) {
        decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
    }

    static void send(int phase, byte[] text, int first, int second) {
        sent++;
        deliver(new int[] {phase, first, second}, text);
    }

    Editable mirror() {
        return mirror;
    }

    void report() {
        int start = Selection.getSelectionStart(mirror);
        int end = Selection.getSelectionEnd(mirror);
        int[] now = {Math.min(start, end), Math.max(start, end), BaseInputConnection.getComposingSpanStart(mirror),
            BaseInputConnection.getComposingSpanEnd(mirror)};
        if (manager != null && !Arrays.equals(now, told)) {
            told = now;
            manager.updateSelection(this, now[0], now[1], now[2], now[3]);
        }
    }

    public void edit(byte[] state) {
        if (connection != null && connection.batching()) {
            held = state;
            return;
        }
        apply(state);
    }

    void release() {
        byte[] state = held;
        held = null;
        if (state != null) {
            apply(state);
        }
    }

    private static int chars(byte[] utf8, int offset) {
        return new String(utf8, 0, Math.max(0, Math.min(offset, utf8.length)), StandardCharsets.UTF_8).length();
    }

    private static String hidden(int length) {
        char[] stars = new char[Math.max(0, length)];
        Arrays.fill(stars, HIDDEN);
        return new String(stars);
    }

    private boolean mirror(byte[] utf8, int[] bytes) {
        String text = new String(utf8, StandardCharsets.UTF_8);
        boolean changed = !TextUtils.equals(mirror, text);
        if (changed) {
            mirror.replace(0, mirror.length(), text);
        }
        Selection.setSelection(mirror, chars(utf8, bytes[0]), chars(utf8, bytes[1]));
        BaseInputConnection.removeComposingSpans(mirror);
        int start = chars(utf8, bytes[2]);
        int end = chars(utf8, bytes[3]);
        if (start < end && connection != null) {
            connection.compose(start, end);
        }
        return changed;
    }

    private void apply(byte[] state) {
        ByteBuffer words = ByteBuffer.wrap(state).order(ByteOrder.LITTLE_ENDIAN);
        int edits = words.getInt(0);
        int length = words.getInt(32);
        if (edits - sent < 0 || state.length < HEADER || length < 0 || length > state.length - HEADER) {
            return;
        }
        int[] bytes = {words.getInt(16), words.getInt(20), words.getInt(24), words.getInt(28)};
        int nextTyped = words.getInt(4);
        int nextField = words.getInt(8);
        int nextFlags = words.getInt(12);
        boolean masked = (nextFlags & MASKED) != 0;
        byte[] utf8 = masked ? hidden(Math.max(bytes[0], bytes[1])).getBytes(StandardCharsets.UTF_8) : Arrays.copyOfRange(state, HEADER, HEADER + length);
        boolean moved = nextField != field || nextFlags != flags;
        boolean keyed = nextTyped != typed;
        boolean outside = edits == accepted && !keyed;
        accepted = edits;
        typed = nextTyped;
        field = nextField;
        flags = nextFlags;
        boolean changed = mirror(utf8, bytes);
        if ((moved || (changed && outside)) && field != NONE && hasFocus() && manager != null) {
            told = new int[] {NONE, NONE, NONE, NONE};
            manager.restartInput(this);
        } else {
            if (changed && keyed) {
                told = new int[] {NONE, NONE, NONE, NONE};
            }
            report();
        }
    }

    private ClipboardManager clipboard() {
        return (ClipboardManager) getContext().getSystemService(Context.CLIPBOARD_SERVICE);
    }

    public void copy(byte[] text) {
        ClipboardManager board = clipboard();
        if (board != null) {
            board.setPrimaryClip(ClipData.newPlainText("JUI", new String(text, StandardCharsets.UTF_8)));
        }
    }

    static byte[] fit(CharSequence text) {
        int end = 0;
        int bytes = 0;
        while (end < text.length()) {
            int point = Character.codePointAt(text, end);
            int size = point < 0x80 ? 1 : point < 0x800 ? 2 : point < 0x10000 ? 3 : 4;
            if (bytes + size > TEXT_BYTES) {
                break;
            }
            bytes += size;
            end += Character.charCount(point);
        }
        return text.subSequence(0, end).toString().getBytes(StandardCharsets.UTF_8);
    }

    public void save(byte[] packed) {
        JuiSave.publish(getContext(), packed);
    }

    public void paste() {
        ClipboardManager board = clipboard();
        ClipData clip = board == null ? null : board.getPrimaryClip();
        if (clip == null || clip.getItemCount() == 0) {
            return;
        }
        CharSequence text = clip.getItemAt(0).coerceToText(getContext());
        if (connection != null) {
            connection.finishComposingText();
        }
        if (text != null && text.length() > 0) {
            send(COMMIT, fit(text), 0, 0);
        }
    }

    public void show(boolean shown) {
        if (manager == null) {
            return;
        }
        if (shown && !hasFocus()) {
            requestFocus();
            manager.restartInput(this);
        }
        if (shown) {
            manager.showSoftInput(this, 0);
        } else {
            manager.hideSoftInputFromWindow(getWindowToken(), 0);
        }
    }

    public void access(byte[] update, boolean more) {
        access.apply(update, more);
    }

    public void inset(int left, int top) {
        access.inset(left, top);
    }

    public boolean hover(int action, float across, float down) {
        return access.hover(action, across, down);
    }

    @Override
    public AccessibilityNodeProvider getAccessibilityNodeProvider() {
        return access;
    }

    @Override
    public boolean onCheckIsTextEditor() {
        return true;
    }

    private int inputType() {
        if ((flags & LOCKED) != 0) {
            return InputType.TYPE_NULL;
        }
        if ((flags & MASKED) != 0) {
            return InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD;
        }
        if ((flags & NUMBER) != 0) {
            return InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL;
        }
        if ((flags & DATE) != 0) {
            return InputType.TYPE_CLASS_DATETIME | InputType.TYPE_DATETIME_VARIATION_DATE;
        }
        if ((flags & TIME) != 0) {
            return InputType.TYPE_CLASS_DATETIME | InputType.TYPE_DATETIME_VARIATION_TIME;
        }
        int lines = (flags & LINES) != 0 ? InputType.TYPE_TEXT_FLAG_MULTI_LINE : 0;
        return InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_AUTO_CORRECT | lines;
    }

    @Override
    public InputConnection onCreateInputConnection(EditorInfo info) {
        int start = Selection.getSelectionStart(mirror);
        int end = Selection.getSelectionEnd(mirror);
        info.inputType = inputType();
        info.imeOptions = EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE;
        info.imeOptions |= (flags & LINES) != 0 ? EditorInfo.IME_FLAG_NO_ENTER_ACTION : 0;
        info.initialSelStart = Math.max(0, Math.min(start, end));
        info.initialSelEnd = Math.max(0, Math.max(start, end));
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            info.setInitialSurroundingText(mirror);
        }
        told = new int[] {info.initialSelStart, info.initialSelEnd, NONE, NONE};
        connection = new JuiConnection(this, mirror);
        return connection;
    }
}
