package io.github.libmonero.smoke;

/** What the smoke test calls. monero_c is loaded first, as the documentation of the archive says, and then the library of the app that links it. */
public final class Native {
    static {
        System.loadLibrary("monero-c");
        System.loadLibrary("smoke");
    }

    private Native() {}

    /** The ABI version of monero_c, as major.minor.patch. */
    public static native String abiVersion();

    /** The primary address of a new wallet of keys, or null when the library fails. */
    public static native String newAddress();
}
