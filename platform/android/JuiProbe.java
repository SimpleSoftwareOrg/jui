package dev.jui.platform;

import android.app.UiAutomation;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityNodeInfo;
import java.util.concurrent.TimeoutException;

public final class JuiProbe implements Runnable, UiAutomation.AccessibilityEventFilter {
    private static final int TRIES = 50;
    private static final int PAUSE_MS = 100;
    private static final int EVENT_MS = 5000;

    private final AccessibilityNodeInfo node;
    private final int action;
    private boolean done;

    private JuiProbe(AccessibilityNodeInfo node, int action) {
        this.node = node;
        this.action = action;
    }

    private static AccessibilityNodeInfo find(AccessibilityNodeInfo node, String text) {
        if (node == null || text.contentEquals(node.getText() == null ? "" : node.getText())) {
            return node;
        }
        for (int index = 0; index < node.getChildCount(); index++) {
            AccessibilityNodeInfo found = find(node.getChild(index), text);
            if (found != null) {
                return found;
            }
        }
        return null;
    }

    private static boolean scrolls(int action) {
        return action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD || action == AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD;
    }

    private static AccessibilityNodeInfo actionable(AccessibilityNodeInfo found, int action) {
        AccessibilityNodeInfo node = found;
        while (node != null && !(scrolls(action) ? node.isScrollable() : node.isFocusable())) {
            node = node.getParent();
        }
        return node;
    }

    private static AccessibilityNodeInfo await(UiAutomation automation, String text, int action) throws InterruptedException {
        AccessibilityNodeInfo node = null;
        for (int tries = 0; node == null && tries < TRIES; tries++) {
            Thread.sleep(PAUSE_MS);
            node = actionable(find(automation.getRootInActiveWindow(), text), action);
        }
        return node;
    }

    @Override
    public void run() {
        done = node.performAction(action);
    }

    @Override
    public boolean accept(AccessibilityEvent event) {
        return event.getEventType() == AccessibilityEvent.TYPE_VIEW_SCROLLED;
    }

    private static String scrolled(UiAutomation automation, JuiProbe scroll) {
        try {
            automation.executeAndWaitForEvent(scroll, scroll, EVENT_MS);
        } catch (TimeoutException silent) {
            return scroll.done ? "silent" : "refused";
        }
        return "done";
    }

    private static String asked(UiAutomation automation, String text, int action) throws InterruptedException {
        AccessibilityNodeInfo node = await(automation, text, action);
        if (node == null) {
            return "missing";
        }
        if (scrolls(action)) {
            return scrolled(automation, new JuiProbe(node, action));
        }
        return node.performAction(action) ? "done" : "refused";
    }

    public static void main(String[] arguments) throws ReflectiveOperationException, InterruptedException {
        Class<?> shell = Class.forName("com.android.uiautomator.core.UiAutomationShellWrapper");
        Object wrapper = shell.getConstructor().newInstance();
        shell.getMethod("connect").invoke(wrapper);
        UiAutomation automation = (UiAutomation) shell.getMethod("getUiAutomation").invoke(wrapper);
        for (int index = 0; index + 1 < arguments.length; index += 2) {
            String answer = asked(automation, arguments[index], Integer.parseInt(arguments[index + 1]));
            System.out.println(arguments[index] + " " + arguments[index + 1] + " " + answer);
        }
        shell.getMethod("disconnect").invoke(wrapper);
        System.exit(0);
    }
}
