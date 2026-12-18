package dev.jui.platform;

import android.app.Activity;
import android.content.Context;
import android.text.InputType;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

public final class JuiInput extends View {
    static final int COMMIT = 1;
    static final int PREEDIT = 2;
    static final int DELETE_SURROUNDING = 3;
    static final int SELECTION = 4;
    static final int COMPOSE_REGION = 5;

    private final InputMethodManager manager;

    static native void deliver(int[] numbers, byte[] text);

    private JuiInput(Activity activity) {
        super(activity);
        manager = (InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    public static JuiInput attach(Activity activity) {
        JuiInput input = new JuiInput(activity);
        int whole = ViewGroup.LayoutParams.MATCH_PARENT;
        activity.addContentView(input, new ViewGroup.LayoutParams(whole, whole));
        return input;
    }

    static void send(int phase, byte[] text, int first, int second) {
        deliver(new int[] {phase, first, second}, text);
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

    @Override
    public boolean onCheckIsTextEditor() {
        return true;
    }

    @Override
    public InputConnection onCreateInputConnection(EditorInfo info) {
        info.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_AUTO_CORRECT;
        info.imeOptions = EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE;
        info.initialSelStart = 0;
        info.initialSelEnd = 0;
        return new JuiConnection(this, manager);
    }
}
