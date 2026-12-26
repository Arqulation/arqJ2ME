/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Enumeration;
import java.util.Vector;
import javax.microedition.io.ConnectionNotFoundException;
import javax.microedition.io.Connector;
import javax.microedition.io.file.ConnectionClosedException;
import javax.microedition.io.file.FileConnection;
import javax.microedition.io.file.IllegalModeException;

// Connector's file: names
public final class Storage implements FileConnection {
    private static final int LONGEST = 255;     // of a path, in UTF-8

    private final int mode;
    private String path;        // as Files has it
    private boolean closed;
    private In in;
    private Out out;

    public static Enumeration roots() {
        Vector roots = new Vector();
        if (Files.room(0) > 0) {
            roots.addElement(Files.ROOT);
        }
        return roots.elements();
    }

    public Storage(String name, int mode) throws IOException {
        int slash = name.startsWith("file://") ? name.indexOf('/', 7) : -1;
        String host = slash < 0 ? null : name.substring(7, slash);
        if (host == null || !(host.length() == 0 || host.equals("localhost"))) {
            throw new IllegalArgumentException(name);
        }
        String all = plain(name.substring(slash + 1));
        if (all.equals("root1")) {
            all = Files.ROOT;
        }
        if (Files.room(0) == 0 || !all.startsWith(Files.ROOT)) {
            throw new ConnectionNotFoundException(name);
        }
        for (int at = 0; at < all.length();) {
            int end = all.indexOf('/', at);
            check(all.substring(at, end < 0 ? all.length() : end));
            at = end < 0 ? all.length() : end + 1;
        }
        this.mode = mode;
        path = found(all);
    }

    // A path with its %20 and the like as the letters they stand for
    private static String plain(String s) throws IOException {
        if (s.indexOf('%') < 0) {
            return s;
        }
        byte[] from = s.getBytes("UTF-8");
        ByteArrayOutputStream to = new ByteArrayOutputStream();
        for (int i = 0; i < from.length; i++) {
            int a = from[i] == '%' && i + 2 < from.length ? Character.digit((char) from[i + 1], 16) : -1;
            int b = a >= 0 ? Character.digit((char) from[i + 2], 16) : -1;
            to.write(b >= 0 ? a << 4 | b : from[i]);
            i += b >= 0 ? 2 : 0;
        }
        return new String(to.toByteArray(), "UTF-8");
    }

    // One name of a path
    private static void check(String name) {
        if (name.length() == 0 || name.equals(".") || name.equals("..") || name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.indexOf(0) >= 0) {
            throw new IllegalArgumentException(name);
        }
    }

    // The path with its / when it's a folder's that's there
    private static String found(String path) {
        return !path.endsWith("/") && Files.about(path + "/", 0) >= 0 ? path + "/" : path;
    }

    private static boolean there(String path) {
        return path.equals(Files.ROOT) || Files.about(path, 0) >= 0;
    }

    // Whether a file or a folder has this name, without its /
    private static boolean taken(String path) {
        return there(path) || there(path + "/");
    }

    private boolean folder() {
        return path.endsWith("/");
    }

    private String bare() {
        return folder() ? path.substring(0, path.length() - 1) : path;
    }

    private void use(int needed) {
        if (closed) {
            throw new ConnectionClosedException();
        }
        if ((mode & needed) == 0) {
            throw new IllegalModeException();
        }
    }

    private void stream(int needed) throws IOException {
        if (closed) {
            throw new IOException("closed");
        }
        use(needed);
        file();
    }

    private void file() throws IOException {
        if (folder() || !there(path)) {
            throw new IOException("no file " + path);
        }
    }

    private void target() throws IOException {
        if (!there(path)) {
            throw new IOException("no " + path);
        }
    }

    private void add(String to) throws IOException {
        String bare = to.endsWith("/") ? to.substring(0, to.length() - 1) : to;
        String over = bare.substring(0, bare.lastIndexOf('/') + 1);
        if (taken(bare)) {
            throw new IOException(to + " is there already");
        }
        if (!there(over)) {
            throw new IOException("no folder " + over);
        }
        if (to.getBytes("UTF-8").length > LONGEST) {
            throw new IOException("too long a name");
        }
        if (!Files.make(to)) {
            throw new IOException("no room");
        }
    }

    private void end() throws IOException {
        In i = in;
        Out o = out;
        if (o != null) {
            o.close();
        }
        if (i != null) {
            i.close();
        }
    }

    private final class In extends InputStream {
        private final String path = Storage.this.path;
        private int at;
        private int marked;
        private boolean ended;

        public int read() throws IOException {
            byte[] one = new byte[1];
            return read(one, 0, 1) < 0 ? -1 : one[0] & 255;
        }

        public int read(byte[] b, int from, int count) throws IOException {
            if (from < 0 || count < 0 || from > b.length - count) {
                throw new IndexOutOfBoundsException();
            }
            int n = ended ? -1 : Files.read(path, at, b, from, count);
            if (n < 0) {
                throw new IOException("closed");
            }
            at += n;
            return n == 0 && count > 0 ? -1 : n;
        }

        public long skip(long count) throws IOException {
            int n = (int) Math.max(0, Math.min(count, available()));
            at += n;
            return n;
        }

        public int available() throws IOException {
            if (ended) {
                throw new IOException("closed");
            }
            return Math.max(0, Files.about(path, 0) - at);
        }

        public boolean markSupported() {
            return true;
        }

        public void mark(int limit) {
            marked = at;
        }

        public void reset() {
            at = marked;
        }

        public void close() {
            ended = true;
            if (in == this) {
                in = null;
            }
        }
    }

    // What's written is kept here for a while, as games write a byte at a time
    private final class Out extends OutputStream {
        private final String path = Storage.this.path;
        private final byte[] kept = new byte[2048];
        private int count;
        private int at;
        private boolean ended;

        Out(int at) {
            this.at = at;
        }

        public void write(int b) throws IOException {
            if (ended) {
                throw new IOException("closed");
            }
            if (count == kept.length) {
                flush();
            }
            kept[count++] = (byte) b;
        }

        public void write(byte[] b, int from, int length) throws IOException {
            if (from < 0 || length < 0 || from > b.length - length) {
                throw new IndexOutOfBoundsException();
            }
            if (ended) {
                throw new IOException("closed");
            }
            if (length > kept.length - count) {
                flush();
            }
            if (length > kept.length) {
                put(b, from, length);
            } else {
                System.arraycopy(b, from, kept, count, length);
                count += length;
            }
        }

        private void put(byte[] b, int from, int length) throws IOException {
            if (!Files.write(path, at, b, from, length)) {
                throw new IOException("no room");
            }
            at += length;
        }

        public void flush() throws IOException {
            int n = count;
            count = 0;
            if (n > 0) {
                put(kept, 0, n);
            }
        }

        public void close() throws IOException {
            if (!ended) {
                ended = true;
                if (out == this) {
                    out = null;
                }
                flush();
            }
        }
    }

    public boolean isOpen() {
        return !closed;
    }

    public void close() {
        closed = true;
    }

    public InputStream openInputStream() throws IOException {
        stream(Connector.READ);
        if (in != null) {
            throw new IOException("there's one open");
        }
        in = new In();
        return in;
    }

    public DataInputStream openDataInputStream() throws IOException {
        return new DataInputStream(openInputStream());
    }

    public OutputStream openOutputStream() throws IOException {
        return openOutputStream(0);
    }

    public DataOutputStream openDataOutputStream() throws IOException {
        return new DataOutputStream(openOutputStream());
    }

    public OutputStream openOutputStream(long byteOffset) throws IOException {
        if (byteOffset < 0) {
            throw new IllegalArgumentException();
        }
        stream(Connector.WRITE);
        if (out != null) {
            throw new IOException("there's one open");
        }
        out = new Out((int) Math.min(byteOffset, Files.about(path, 0)));
        return out;
    }

    public long totalSize() {
        use(Connector.READ);
        return Files.room(0);
    }

    public long usedSize() {
        use(Connector.READ);
        return Files.room(1);
    }

    public long availableSize() {
        use(Connector.READ);
        return Files.room(0) - Files.room(1);
    }

    public long directorySize(boolean includeSubDirs) throws IOException {
        use(Connector.READ);
        if (!there(path)) {
            return -1;
        }
        if (!folder()) {
            throw new IOException("not a folder");
        }
        long all = 0;
        String name;
        for (int i = 0; (name = Files.name(i)) != null; i++) {
            if (name.startsWith(path) && (includeSubDirs || name.indexOf('/', path.length()) < 0)) {
                all += Files.about(name, 0);
            }
        }
        return all;
    }

    public long fileSize() throws IOException {
        use(Connector.READ);
        if (folder()) {
            throw new IOException("a folder");
        }
        return Files.about(path, 0);
    }

    public boolean canRead() {
        return exists();
    }

    public boolean canWrite() {
        return exists();
    }

    public boolean isHidden() {
        use(Connector.READ);
        return Files.about(path, 1) > 0;
    }

    public void setReadable(boolean readable) throws IOException {
        use(Connector.WRITE);
        target();
    }

    public void setWritable(boolean writable) throws IOException {
        use(Connector.WRITE);
        target();
    }

    public void setHidden(boolean hidden) throws IOException {
        use(Connector.WRITE);
        target();
        Files.hide(path, hidden);
    }

    public Enumeration list() throws IOException {
        return list("*", false);
    }

    public Enumeration list(String filter, boolean includeHidden) throws IOException {
        use(Connector.READ);
        if (filter.indexOf('/') >= 0) {
            throw new IllegalArgumentException(filter);
        }
        target();
        if (!folder()) {
            throw new IOException("not a folder");
        }
        Vector names = new Vector();
        String name;
        for (int i = 0; (name = Files.name(i)) != null; i++) {
            int slash = name.startsWith(path) ? name.indexOf('/', path.length()) : -1;
            if (name.startsWith(path) && name.length() > path.length() && (slash < 0 || slash == name.length() - 1) && (includeHidden || Files.about(name, 1) == 0)) {
                String last = name.substring(path.length());
                if (matches(filter, 0, slash < 0 ? last : last.substring(0, last.length() - 1), 0)) {
                    names.addElement(last);
                }
            }
        }
        return names.elements();
    }

    private static boolean matches(String filter, int f, String name, int n) {
        for (; f < filter.length(); f++, n++) {
            if (filter.charAt(f) == '*') {
                while (f < filter.length() && filter.charAt(f) == '*') {
                    f++;
                }
                for (int i = n; i <= name.length(); i++) {
                    if (f == filter.length() || matches(filter, f, name, i)) {
                        return true;
                    }
                }
                return false;
            }
            if (n >= name.length() || filter.charAt(f) != name.charAt(n)) {
                return false;
            }
        }
        return n == name.length();
    }

    public void create() throws IOException {
        use(Connector.WRITE);
        if (folder()) {
            throw new IOException("a folder's name");
        }
        add(path);
    }

    public void mkdir() throws IOException {
        use(Connector.WRITE);
        if (path.equals(Files.ROOT)) {
            throw new IOException("there already");
        }
        String to = bare() + "/";
        add(to);
        path = to;
    }

    public boolean exists() {
        use(Connector.READ);
        path = found(path);
        return there(path);
    }

    public boolean isDirectory() {
        return exists() && folder();
    }

    public void delete() throws IOException {
        use(Connector.WRITE);
        target();
        if (path.equals(Files.ROOT)) {
            throw new IOException("the root");
        }
        String name;
        for (int i = 0; folder() && (name = Files.name(i)) != null; i++) {
            if (name.startsWith(path) && name.length() > path.length()) {
                throw new IOException("not empty");
            }
        }
        end();
        Files.remove(path);
    }

    public void rename(String newName) throws IOException {
        use(Connector.WRITE);
        String name = newName.endsWith("/") && folder() ? newName.substring(0, newName.length() - 1) : newName;
        check(name);
        target();
        if (path.equals(Files.ROOT)) {
            throw new IOException("the root");
        }
        String bare = bare();
        String to = bare.substring(0, bare.lastIndexOf('/') + 1) + name;
        if (taken(to)) {
            throw new IOException(name + " is there already");
        }
        end();
        to = folder() ? to + "/" : to;
        if (to.getBytes("UTF-8").length > LONGEST || !Files.rename(path, to)) {
            throw new IOException("no room");
        }
        path = to;
    }

    public void truncate(long byteOffset) throws IOException {
        use(Connector.WRITE);
        if (byteOffset < 0) {
            throw new IllegalArgumentException();
        }
        file();
        if (out != null) {
            out.flush();
        }
        if (byteOffset < Files.about(path, 0)) {
            Files.cut(path, (int) byteOffset);
        }
    }

    public void setFileConnection(String fileName) throws IOException {
        if (closed) {
            throw new ConnectionClosedException();
        }
        if (fileName == null) {
            throw new NullPointerException();
        }
        if (!folder()) {
            throw new IOException("not a folder");
        }
        target();
        if (fileName.equals("..")) {
            if (path.equals(Files.ROOT)) {
                throw new IOException("the root");
            }
            String bare = bare();
            path = bare.substring(0, bare.lastIndexOf('/') + 1);
            return;
        }
        check(fileName.endsWith("/") ? fileName.substring(0, fileName.length() - 1) : fileName);
        String to = found(path + fileName);
        if (!there(to)) {
            throw new IllegalArgumentException(fileName);
        }
        path = to;
    }

    public String getName() {
        String bare = bare();
        return path.equals(Files.ROOT) ? "" : path.substring(bare.lastIndexOf('/') + 1);
    }

    public String getPath() {
        String bare = bare();
        return "/" + (path.equals(Files.ROOT) ? path : path.substring(0, bare.lastIndexOf('/') + 1));
    }

    public String getURL() {
        StringBuffer url = new StringBuffer("file:///");
        byte[] all;
        try {
            all = path.getBytes("UTF-8");
        } catch (IOException e) {
            all = path.getBytes();
        }
        for (int i = 0; i < all.length; i++) {
            int c = all[i] & 255;
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || "/-_.!~*'()$&+,:=@".indexOf(c) >= 0) {
                url.append((char) c);
            } else {
                url.append('%').append("0123456789ABCDEF".charAt(c >> 4)).append("0123456789ABCDEF".charAt(c & 15));
            }
        }
        return url.toString();
    }

    public long lastModified() {
        use(Connector.READ);
        return Files.time(path);
    }
}
