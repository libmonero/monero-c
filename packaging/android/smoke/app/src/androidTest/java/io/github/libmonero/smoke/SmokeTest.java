package io.github.libmonero.smoke;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotEquals;
import static org.junit.Assert.assertNotNull;

import android.content.Context;
import android.system.Os;
import android.system.OsConstants;
import androidx.test.platform.app.InstrumentationRegistry;
import java.io.IOException;
import java.util.zip.ZipFile;
import org.junit.Test;

/**
 * Runs in the app on a device or an emulator: the libraries come from the archive through Gradle, and the native code of the app was built against
 * its Prefab package. The ABI version to expect is the instrumentation argument "abi".
 */
public class SmokeTest {
    /**
     * The plugin packs the libraries of the archive into the APK, and for an app with a minSdk of 23 or more it leaves them there, so the system
     * maps them from the APK and no folder of the app has them. The APK is the one that says what is in it, for both ABIs, and the device is not
     * the only one that they have to be right for.
     */
    @Test
    public void thePluginPackedBothAbisIntoTheApk() throws IOException {
        Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        try (ZipFile apk = new ZipFile(context.getApplicationInfo().sourceDir)) {
            for (String abi : new String[] {"arm64-v8a", "x86_64"}) {
                String name = "lib/" + abi + "/libmonero-c.so";
                assertNotNull("no " + name + " in the APK", apk.getEntry(name));
            }
        }
    }

    @Test
    public void theLibraryLoadsAndReportsTheAbiVersion() {
        String expected = InstrumentationRegistry.getArguments().getString("abi");
        assertNotNull("pass the ABI version as -e abi <major.minor.patch>", expected);
        assertEquals(expected, Native.abiVersion());
    }

    @Test
    public void theLibraryMakesAWalletOfKeys() {
        String first = Native.newAddress();
        String second = Native.newAddress();
        assertNotNull(first);
        assertNotNull(second);
        assertEquals(95, first.length());
        assertNotEquals("two random wallets have one address", first, second);
    }

    /** With the argument "pageSize", the test fails on a device that has other pages, so a job that wants 16 KB pages knows that it has them. */
    @Test
    public void theDeviceHasThePagesThatWereAskedFor() {
        String expected = InstrumentationRegistry.getArguments().getString("pageSize");
        if (expected == null) return;
        assertEquals(Long.parseLong(expected), Os.sysconf(OsConstants._SC_PAGESIZE));
        // loaded by the first call to the library, which fails when a segment is not aligned to the pages
        assertNotNull(Native.abiVersion());
    }

    @Test
    public void theLibraryPointsOpenSslAtTheCertificatesOfTheSystem() throws Exception {
        Native.abiVersion();
        assertEquals("/system/etc/security/cacerts", Os.getenv("SSL_CERT_DIR"));
    }
}
