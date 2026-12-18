package dev.jui.platform;

import android.text.Editable;
import android.text.Selection;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.InputMethodManager;
import java.nio.charset.StandardCharsets;

final class JuiConnection extends BaseInputConnection {
    private static final byte[] NOTHING = new byte[0];

    private final View view;
    private final InputMethodManager manager;
    private int depth;

    JuiConnection(View view, InputMethodManager manager) {
        super(view, true);
        this.view = view;
        this.manager = manager;
    }

    private static byte[] utf8(CharSequence text) {
        return text == null ? NOTHING : text.toString().getBytes(StandardCharsets.UTF_8);
    }

    private int bytes(int from, int to) {
        Editable editable = getEditable();
        int start = Math.max(0, Math.min(from, editable.length()));
        int end = Math.max(start, Math.min(to, editable.length()));
        return utf8(editable.subSequence(start, end)).length;
    }

    private int selectionStart() {
        return Math.max(0, Selection.getSelectionStart(getEditable()));
    }

    private int selectionEnd() {
        return Math.max(selectionStart(), Selection.getSelectionEnd(getEditable()));
    }

    private void report() {
        Editable editable = getEditable();
        if (depth == 0 && manager != null) {
            manager.updateSelection(view, selectionStart(), selectionEnd(), getComposingSpanStart(editable), getComposingSpanEnd(editable));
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
        report();
        return depth > 0;
    }

    @Override
    public boolean setComposingText(CharSequence text, int position) {
        boolean done = super.setComposingText(text, position);
        int start = Math.max(0, getComposingSpanStart(getEditable()));
        int caret = bytes(start, Math.max(start, selectionStart()));
        JuiInput.send(JuiInput.PREEDIT, utf8(text), caret, caret);
        report();
        return done;
    }

    @Override
    public boolean commitText(CharSequence text, int position) {
        boolean done = super.commitText(text, position);
        JuiInput.send(JuiInput.COMMIT, utf8(text), 0, 0);
        report();
        return done;
    }

    @Override
    public boolean finishComposingText() {
        Editable editable = getEditable();
        int start = getComposingSpanStart(editable);
        int end = getComposingSpanEnd(editable);
        CharSequence composed = start >= 0 && end > start ? editable.subSequence(start, end).toString() : "";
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
        Editable editable = getEditable();
        return deleteSurroundingText(units(editable, selectionStart(), before, -1), units(editable, selectionEnd(), after, 1));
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

    @Override
    public boolean sendKeyEvent(KeyEvent event) {
        boolean erase = event.getAction() == KeyEvent.ACTION_DOWN && event.getKeyCode() == KeyEvent.KEYCODE_DEL;
        int start = selectionStart();
        int end = selectionEnd();
        if (erase && (end > start || start > 0)) {
            getEditable().delete(end > start ? start : start - units(getEditable(), start, 1, -1), end);
        }
        return super.sendKeyEvent(event);
    }
}
