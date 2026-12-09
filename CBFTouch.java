package cbf;

import android.app.Activity;
import android.view.MotionEvent;
import android.view.Window;
import java.lang.reflect.InvocationHandler;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;

/**
 * Se mete en el Window.Callback de la Activity y reenvía a C++ cada evento
 * táctil con su hora REAL (MotionEvent.getEventTime, base CLOCK_MONOTONIC),
 * en el hilo de UI y antes de que el juego lo encole para el hilo GL.
 * No consume nada: el evento sigue su camino normal.
 */
public final class CBFTouch {
    private static native void nativeOnTouch(int action, long eventTimeMs);

    public static void install(final Activity activity) {
        activity.runOnUiThread(new Runnable() {
            @Override public void run() {
                final Window window = activity.getWindow();
                final Window.Callback original = window.getCallback();
                if (original == null) return;

                Window.Callback proxy = (Window.Callback) Proxy.newProxyInstance(
                    Window.Callback.class.getClassLoader(),
                    new Class<?>[] { Window.Callback.class },
                    new InvocationHandler() {
                        @Override public Object invoke(Object p, Method m, Object[] args) throws Throwable {
                            if (args != null && args.length == 1
                                    && args[0] instanceof MotionEvent
                                    && "dispatchTouchEvent".equals(m.getName())) {
                                MotionEvent e = (MotionEvent) args[0];
                                int a = e.getActionMasked();
                                // 0 DOWN, 1 UP, 3 CANCEL, 5 POINTER_DOWN, 6 POINTER_UP
                                if (a == 0 || a == 1 || a == 3 || a == 5 || a == 6) {
                                    nativeOnTouch(a, e.getEventTime());
                                }
                            }
                            try {
                                return m.invoke(original, args);
                            } catch (InvocationTargetException ex) {
                                throw ex.getCause();
                            }
                        }
                    });
                window.setCallback(proxy);
            }
        });
    }
}
