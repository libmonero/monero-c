import com.sun.jna.Library;
import com.sun.jna.Native;
import com.sun.jna.Platform;
import com.sun.jna.ptr.IntByReference;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Enumeration;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * Loads monero_c from the JAR of the library with JNA and checks its ABI version. JNA finds the files of a platform in a folder of the JAR that is
 * named by its resource prefix, which is also the name of the folder in the JAR, and nothing else checks that the two are the same. The files of
 * the folder go to one directory, which is jna.library.path, because JNA extracts only the library that it loads, and libmonero-c finds libusb next
 * to itself on Linux.
 *
 * Run: java -cp jna.jar --source 21 JnaSmoke.java <jar> <major.minor.patch>
 */
public class JnaSmoke {
    /** The functions of monero_c that the test calls. */
    public interface MoneroC extends Library {
        int monero_utils_get_abi_version(IntByReference major, IntByReference minor, IntByReference patch);
    }

    public static void main(String[] args) throws IOException {
        if (args.length != 2) {
            System.err.println("usage: JnaSmoke <jar> <major.minor.patch>");
            System.exit(2);
        }
        String folder = Platform.RESOURCE_PREFIX + "/";
        Path directory = Files.createTempDirectory("monero-native-jna");
        int extracted = 0;
        try (ZipFile jar = new ZipFile(args[0])) {
            Enumeration<? extends ZipEntry> entries = jar.entries();
            while (entries.hasMoreElements()) {
                ZipEntry entry = entries.nextElement();
                if (entry.isDirectory() || !entry.getName().startsWith(folder)) continue;
                try (InputStream in = jar.getInputStream(entry)) {
                    Files.copy(in, directory.resolve(entry.getName().substring(folder.length())));
                    extracted++;
                }
            }
        }
        if (extracted == 0) throw new IllegalStateException("the JAR has no folder " + folder + ", which is the resource prefix of JNA " + Native.VERSION);
        System.setProperty("jna.library.path", directory.toString());

        MoneroC library = Native.load("monero-c", MoneroC.class);
        IntByReference major = new IntByReference();
        IntByReference minor = new IntByReference();
        IntByReference patch = new IntByReference();
        int result = library.monero_utils_get_abi_version(major, minor, patch);
        if (result != 0) throw new IllegalStateException("monero_utils_get_abi_version() returned " + result);
        String actual = major.getValue() + "." + minor.getValue() + "." + patch.getValue();
        if (!actual.equals(args[1])) throw new IllegalStateException("the ABI version is " + actual + ", expected " + args[1]);
        System.out.println("ok    " + Platform.RESOURCE_PREFIX + " with JNA " + Native.VERSION + ": ABI version " + actual);
    }
}
