package dev.jui.platform;

import android.text.Editable;
import android.text.Selection;
import android.view.KeyEvent;
import android.view.inputmethod.BaseInputConnection;
import java.nio.charset.StandardCharsets;

final class JuiConnection extends BaseInputConnection {
    private static final byte[] NOTHING = new byte[0];

    private final JuiInput input;
    private final Editable mirror;
    private int depth;

    JuiConnection(JuiInput input, Editable mirror) {
        super(input, true);
        this.input = input;
        this.mirror = mirror;
    }

    @Override
    public Editable getEditable() {
        return mirror;
    }

    void compose(int start, int end) {
        depth++;
        super.setComposingRegion(start, end);
        depth--;
    }

    boolean batching() {
        return depth > 0;
    }

    private static byte[] utf8(CharSequence text) {
        return text == null ? NOTHING : text.toString().getBytes(StandardCharsets.UTF_8);
    }

    private int bytes(int from, int to) {
        int start = Math.max(0, Math.min(from, mirror.length()));
        int end = Math.max(start, Math.min(to, mirror.length()));
        return utf8(mirror.subSequence(start, end)).length;
    }

    private int selectionStart() {
        return Math.max(0, Math.min(Selection.getSelectionStart(mirror), Selection.getSelectionEnd(mirror)));
    }

    private int selectionEnd() {
        return Math.max(selectionStart(), Math.max(Selection.getSelectionStart(mirror), Selection.getSelectionEnd(mirror)));
    }

    private void report() {
        if (depth == 0) {
            input.report();
        }
    }

    @Override
    public boolean beginBatchEdit() {
        depth++;
        return true;
    }

    @Override
    public boolean endBatchEdit() {
        depth = Math.max(0, depth - 1);
        if (depth == 0) {
            input.release();
        }
        report();
        return depth > 0;
    }

    @Override
    public boolean setComposingText(CharSequence text, int position) {
        boolean done = super.setComposingText(text, position);
        int start = Math.max(0, getComposingSpanStart(mirror));
        int caret = bytes(start, Math.max(start, selectionStart()));
        JuiInput.send(JuiInput.PREEDIT, utf8(text), caret, caret);
        report();
        return done;
    }

    @Override
    public boolean commitText(CharSequence text, int position) {
        boolean done = super.commitText(text, position);
        JuiInput.send(JuiInput.COMMIT, JuiInput.fit(text), 0, 0);
        report();
        return done;
    }

    @Override
    public boolean finishComposingText() {
        int start = getComposingSpanStart(mirror);
        int end = getComposingSpanEnd(mirror);
        CharSequence composed = start >= 0 && end > start ? mirror.subSequence(start, end).toString() : "";
        boolean done = super.finishComposingText();
        if (composed.length() > 0) {
            JuiInput.send(JuiInput.COMMIT, utf8(composed), 0, 0);
        }
        report();
        return done;
    }

    @Override
    public boolean deleteSurroundingText(int before, int after) {
        int start = selectionStart();
        int end = selectionEnd();
        int removedBefore = bytes(start - Math.max(0, before), start);
        int removedAfter = bytes(end, end + Math.max(0, after));
        boolean done = super.deleteSurroundingText(before, after);
        JuiInput.send(JuiInput.DELETE_SURROUNDING, NOTHING, removedBefore, removedAfter);
        report();
        return done;
    }

    private static int units(CharSequence text, int index, int points, int step) {
        int at = index;
        for (int count = 0; count < points && at + step >= 0 && at + step <= text.length(); count++) {
            at += step;
            boolean pair = at > 0 && at < text.length() && Character.isHighSurrogate(text.charAt(at - 1)) && Character.isLowSurrogate(text.charAt(at));
            at += pair ? step : 0;
        }
        return Math.abs(at - index);
    }

    @Override
    public boolean deleteSurroundingTextInCodePoints(int before, int after) {
        return deleteSurroundingText(units(mirror, selectionStart(), before, -1), units(mirror, selectionEnd(), after, 1));
    }

    @Override
    public boolean setSelection(int start, int end) {
        boolean done = super.setSelection(start, end);
        JuiInput.send(JuiInput.SELECTION, NOTHING, bytes(0, start), bytes(0, end));
        report();
        return done;
    }

    @Override
    public boolean setComposingRegion(int start, int end) {
        boolean done = super.setComposingRegion(start, end);
        JuiInput.send(JuiInput.COMPOSE_REGION, NOTHING, bytes(0, Math.min(start, end)), bytes(0, Math.max(start, end)));
        report();
        return done;
    }

    private void erase() {
        int start = selectionStart();
        int end = selectionEnd();
        if (end > start || start > 0) {
            mirror.delete(end > start ? start : start - units(mirror, start, 1, -1), end);
        }
    }

    private static void press(int code, int meta) {
        JuiInput.send(JuiInput.KEY_DOWN, NOTHING, code, meta);
        JuiInput.send(JuiInput.KEY_UP, NOTHING, code, meta);
    }

    @Override
    public boolean sendKeyEvent(KeyEvent event) {
        int action = event.getAction();
        if (action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP) {
            return false;
        }
        boolean down = action == KeyEvent.ACTION_DOWN;
        if (down && event.getKeyCode() == KeyEvent.KEYCODE_DEL) {
            erase();
        }
        JuiInput.send(down ? JuiInput.KEY_DOWN : JuiInput.KEY_UP, NOTHING, event.getKeyCode(), event.getMetaState());
        report();
        return true;
    }

    @Override
    public boolean performEditorAction(int action) {
        finishComposingText();
        boolean done = super.performEditorAction(action);
        input.show(false);
        return done;
    }

    private static int letter(int id) {
        switch (id) {
            case android.R.id.selectAll:
                return KeyEvent.KEYCODE_A;
            case android.R.id.cut:
                return KeyEvent.KEYCODE_X;
            case android.R.id.copy:
                return KeyEvent.KEYCODE_C;
            case android.R.id.paste:
            case android.R.id.pasteAsPlainText:
                return KeyEvent.KEYCODE_V;
            default:
                return 0;
        }
    }

    @Override
    public boolean performContextMenuAction(int id) {
        int code = letter(id);
        if (code == 0) {
            return false;
        }
        press(code, KeyEvent.META_CTRL_ON);
        return true;
    }
}
