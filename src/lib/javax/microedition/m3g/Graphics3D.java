package javax.microedition.m3g;

/**
 * JSR-184's renderer, without any rendering yet. Some 2D games fetch it once at start and never use it, and stop if the
 * class is missing. A game that goes on to draw in 3D stops with a missing method, which the log names.
 */
public final class Graphics3D {
    private static final Graphics3D instance = new Graphics3D();

    private Graphics3D() {
    }

    public static Graphics3D getInstance() {
        return instance;
    }
}
