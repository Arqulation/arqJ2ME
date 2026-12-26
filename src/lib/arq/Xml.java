/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.Reader;
import java.util.Vector;
import javax.microedition.io.Connector;
import javax.xml.parsers.SAXParser;
import org.xml.sax.Attributes;
import org.xml.sax.ContentHandler;
import org.xml.sax.DTDHandler;
import org.xml.sax.EntityResolver;
import org.xml.sax.ErrorHandler;
import org.xml.sax.InputSource;
import org.xml.sax.Locator;
import org.xml.sax.SAXException;
import org.xml.sax.SAXNotRecognizedException;
import org.xml.sax.SAXNotSupportedException;
import org.xml.sax.SAXParseException;
import org.xml.sax.XMLReader;
import org.xml.sax.helpers.DefaultHandler;

// Reads XML 1.0 from start to end. It doesn't validate: a document type's own rules are passed over, all but the plain
// texts it gives names to (<!ENTITY name "text">)
final class Xml extends SAXParser implements XMLReader, Attributes, Locator {
    static final String NAMESPACES = "http://xml.org/sax/features/namespaces";
    private static final String PREFIXES = "http://xml.org/sax/features/namespace-prefixes";
    private static final int DEEPEST = 16;      // names in the texts of names

    private boolean namespaces;
    private ContentHandler content = new DefaultHandler();
    private DTDHandler types;
    private EntityResolver resolver;
    private ErrorHandler errors;

    private Reader in;
    private InputSource source;
    private int next;           // the character that's to come, or -1
    private int line;
    private int column;
    private char[] text = new char[256];
    private int length;
    private final Vector attributes = new Vector();     // name, value
    private final Vector spaces = new Vector();         // prefix, address
    private final Vector entities = new Vector();       // name, text

    Xml(boolean namespaces) {
        this.namespaces = namespaces;
    }

    public void parse(InputStream in, DefaultHandler handler) throws SAXException, IOException {
        if (in == null) {
            throw new IllegalArgumentException();
        }
        parse(new InputSource(in), handler);
    }

    public void parse(InputSource in, DefaultHandler handler) throws SAXException, IOException {
        if (in == null) {
            throw new IllegalArgumentException();
        }
        if (handler != null) {
            content = handler;
            types = handler;
            resolver = handler;
            errors = handler;
        }
        parse(in);
    }

    public void parse(String systemId) throws IOException, SAXException {
        parse(new InputSource(systemId));
    }

    public void parse(InputSource input) throws IOException, SAXException {
        source = input;
        attributes.removeAllElements();
        spaces.removeAllElements();
        entities.removeAllElements();
        length = 0;
        line = 1;
        column = 1;
        in = input.getCharacterStream();
        if (in == null) {
            InputStream bytes = input.getByteStream();
            in = reader(bytes != null ? bytes : Connector.openInputStream(input.getSystemId()), input.getEncoding());
        }
        next = in.read();
        if (next == 0xfeff) {
            next = in.read();
        }
        try {
            document();
        } finally {
            in.close();
            in = null;
        }
    }

    // What the bytes are written in: by how they start, or else as the document itself says
    private static Reader reader(InputStream in, String encoding) throws IOException {
        byte[] start = new byte[128];
        int n = 0;
        while (n < start.length) {
            int c = in.read();
            if (c < 0) {
                break;
            }
            start[n++] = (byte) c;
            if (c == '>') {
                break;
            }
        }
        if (encoding == null) {
            int a = n > 1 ? start[0] & 255 : 0;
            int b = n > 1 ? start[1] & 255 : 0;
            encoding = "UTF-8";
            if ((a == 0xfe && b == 0xff) || (a == 0xff && b == 0xfe)) {
                encoding = "UTF-16";
            } else if (a == 0 && b == '<') {
                encoding = "UTF-16BE";
            } else if (a == '<' && b == 0) {
                encoding = "UTF-16LE";
            } else {
                String said = new String(start, 0, n, "ISO-8859-1");
                int at = said.startsWith("<?xml") ? said.indexOf("encoding") : -1;
                int from = at;
                while (from >= 0 && from < n && said.charAt(from) != '"' && said.charAt(from) != '\'') {
                    from++;
                }
                int to = from >= 0 && from < n ? said.indexOf(said.charAt(from), from + 1) : -1;
                if (to > 0) {
                    encoding = said.substring(from + 1, to);
                }
            }
        }
        return new InputStreamReader(new Joined(start, n, in), encoding);
    }

    // The bytes that were looked at, and the rest
    private static final class Joined extends InputStream {
        private final byte[] start;
        private final int length;
        private final InputStream rest;
        private int at;

        Joined(byte[] start, int length, InputStream rest) {
            this.start = start;
            this.length = length;
            this.rest = rest;
        }

        public int read() throws IOException {
            return at < length ? start[at++] & 255 : rest.read();
        }

        public int read(byte[] to, int offset, int count) throws IOException {
            if (at >= length) {
                return rest.read(to, offset, count);
            }
            int n = Math.min(count, length - at);
            System.arraycopy(start, at, to, offset, n);
            at += n;
            return n;
        }

        public void close() throws IOException {
            rest.close();
        }
    }

    private void document() throws IOException, SAXException {
        boolean had = false;
        content.setDocumentLocator(this);
        content.startDocument();
        for (;;) {
            skipSpace();
            if (next < 0) {
                break;
            }
            if (next != '<') {
                fail("text outside the document's element");
            }
            take();
            if (next == '?') {
                instruction();
            } else if (next == '!') {
                take();
                if (next == '-') {
                    comment();
                } else {
                    type();
                }
            } else {
                if (had) {
                    fail("a second element beside the document's");
                }
                had = true;
                elements();
            }
        }
        if (!had) {
            fail("no element");
        }
        content.endDocument();
    }

    // The document's element with all that's in it, from past its first <
    private void elements() throws IOException, SAXException {
        Vector open = new Vector();     // each one's name, and how many of spaces were there before it
        element(open);
        while (!open.isEmpty()) {
            if (next < 0) {
                fail("the document ends inside " + open.elementAt(open.size() - 2));
            } else if (next == '&') {
                reference(0);
            } else if (next != '<') {
                add(take());
            } else {
                take();
                if (next == '!') {
                    take();
                    if (next == '[') {
                        expect("[CDATA[");
                        until("]]>", true);
                    } else {
                        comment();
                    }
                } else if (next == '?') {
                    flush();
                    instruction();
                } else if (next == '/') {
                    flush();
                    take();
                    String name = name();
                    skipSpace();
                    expect(">");
                    if (!name.equals(open.elementAt(open.size() - 2))) {
                        fail("</" + name + "> for " + open.elementAt(open.size() - 2));
                    }
                    end(open);
                } else {
                    flush();
                    element(open);
                }
            }
        }
    }

    private void element(Vector open) throws IOException, SAXException {
        String name = name();
        open.addElement(name);
        open.addElement(new Integer(spaces.size()));
        attributes.removeAllElements();
        for (;;) {
            boolean apart = space(next);
            skipSpace();
            if (next == '>' || next == '/') {
                break;
            }
            if (!apart) {
                fail("no space before an attribute of " + name);
            }
            String attribute = name();
            skipSpace();
            expect("=");
            skipSpace();
            String value = quoted(true);
            if (getIndex(attribute) >= 0) {
                fail(attribute + " twice in " + name);
            }
            attributes.addElement(attribute);
            attributes.addElement(value);
        }
        if (namespaces) {
            for (int i = attributes.size() - 2; i >= 0; i -= 2) {
                String attribute = (String) attributes.elementAt(i);
                if (attribute.equals("xmlns") || attribute.startsWith("xmlns:")) {
                    String prefix = attribute.length() > 6 ? attribute.substring(6) : "";
                    spaces.addElement(prefix);
                    spaces.addElement(attributes.elementAt(i + 1));
                    attributes.removeElementAt(i + 1);
                    attributes.removeElementAt(i);
                    content.startPrefixMapping(prefix, (String) spaces.lastElement());
                }
            }
        }
        boolean empty = next == '/';
        if (empty) {
            take();
        }
        expect(">");
        content.startElement(address(name, true), local(name), name, this);
        if (empty) {
            end(open);
        }
    }

    private void end(Vector open) throws SAXException {
        String name = (String) open.elementAt(open.size() - 2);
        int before = ((Integer) open.lastElement()).intValue();
        open.setSize(open.size() - 2);
        content.endElement(address(name, true), local(name), name);
        while (spaces.size() > before) {
            String prefix = (String) spaces.elementAt(spaces.size() - 2);
            spaces.setSize(spaces.size() - 2);
            content.endPrefixMapping(prefix);
        }
    }

    // The address a name's prefix stands for. A name without one is in the plain xmlns, unless it's an attribute's
    private String address(String name, boolean element) {
        int colon = name.indexOf(':');
        if (!namespaces || (colon < 0 && !element)) {
            return "";
        }
        String prefix = colon < 0 ? "" : name.substring(0, colon);
        for (int i = spaces.size() - 2; i >= 0; i -= 2) {
            if (spaces.elementAt(i).equals(prefix)) {
                return (String) spaces.elementAt(i + 1);
            }
        }
        return prefix.equals("xml") ? "http://www.w3.org/XML/1998/namespace" : "";
    }

    private String local(String name) {
        return namespaces ? name.substring(name.indexOf(':') + 1) : "";
    }

    // <?target data?>, from its first ?
    private void instruction() throws IOException, SAXException {
        take();
        String target = name();
        skipSpace();
        int from = length;
        until("?>", true);
        String data = new String(text, from, length - from);
        length = from;
        if (!target.equals("xml")) {
            content.processingInstruction(target, data);
        }
    }

    // <!-- -->, from its first -
    private void comment() throws IOException, SAXException {
        expect("--");
        until("-->", false);
    }

    // <!DOCTYPE >, from its D
    private void type() throws IOException, SAXException {
        expect("DOCTYPE");
        boolean inside = false;
        while (inside || next != '>') {
            if (next < 0) {
                fail("the document ends inside its DOCTYPE");
            } else if (next == '"' || next == '\'') {
                quoted(false);
            } else if (next == '[' || next == ']') {
                inside = take() == '[';
            } else if (next == '<') {
                take();
                if (next == '?') {
                    until("?>", false);
                } else if (next == '!') {
                    take();
                    if (next == '-') {
                        comment();
                    } else if (name().equals("ENTITY")) {
                        entity();
                    }
                }
            } else {
                take();
            }
        }
        take();
    }

    private void entity() throws IOException, SAXException {
        skipSpace();
        if (next == '%') {
            return;
        }
        String name = name();
        skipSpace();
        if (next == '"' || next == '\'') {
            String value = quoted(false);
            if (find(entities, name) < 0) {
                entities.addElement(name);
                entities.addElement(value);
            }
        }
    }

    // &name; or &#number;, added to the text
    private void reference(int depth) throws IOException, SAXException {
        take();
        StringBuffer name = new StringBuffer();
        while (next != ';') {
            if (next < 0 || space(next) || next == '<' || next == '&' || name.length() > 255) {
                fail("& without its ;");
            }
            name.append((char) take());
        }
        take();
        refer(name.toString(), depth);
    }

    private void refer(String name, int depth) throws SAXException {
        if (name.startsWith("#")) {
            int c = 0;
            try {
                c = name.startsWith("#x") ? Integer.parseInt(name.substring(2), 16) : Integer.parseInt(name.substring(1));
            } catch (NumberFormatException e) {
                fail("&" + name + ";");
            }
            if (c <= 0 || c > 0x10ffff) {
                fail("&" + name + ";");
            }
            if (c > 0xffff) {
                add(0xd800 + (c - 0x10000 >> 10));
                c = 0xdc00 + (c & 0x3ff);
            }
            add(c);
            return;
        }
        int plain = name.equals("lt") ? '<' : name.equals("gt") ? '>' : name.equals("amp") ? '&' : name.equals("quot") ? '"' : name.equals("apos") ? '\'' : 0;
        if (plain != 0) {
            add(plain);
            return;
        }
        int at = find(entities, name);
        if (at < 0 || depth >= DEEPEST) {
            fail("&" + name + "; isn't known");
        }
        String value = (String) entities.elementAt(at + 1);
        for (int i = 0; i < value.length(); i++) {
            int end = value.charAt(i) == '&' ? value.indexOf(';', i) : -1;
            if (end > 0) {
                refer(value.substring(i + 1, end), depth + 1);
                i = end;
            } else {
                add(value.charAt(i));
            }
        }
    }

    // What's between two quotes; with the names in it put in, if it's an attribute's
    private String quoted(boolean value) throws IOException, SAXException {
        int quote = next;
        if (quote != '"' && quote != '\'') {
            fail("no quote before a value");
        }
        take();
        int from = length;
        while (next != quote) {
            if (next < 0 || (value && next == '<')) {
                fail("a value without its last quote");
            } else if (value && next == '&') {
                reference(0);
            } else {
                int c = take();
                add(value && space(c) ? ' ' : c);
            }
        }
        take();
        String s = new String(text, from, length - from);
        length = from;
        return s;
    }

    private String name() throws IOException, SAXException {
        int from = length;
        while (next > ' ' && "=<>/?!\"'&;[](),%".indexOf(next) < 0) {
            add(take());
        }
        if (length == from) {
            fail("no name");
        }
        String s = new String(text, from, length - from).intern();
        length = from;
        return s;
    }

    // All up to these characters, and past them
    private void until(String end, boolean keep) throws IOException, SAXException {
        int from = length;
        int last = end.length();
        for (;;) {
            if (next < 0) {
                fail("the document ends before a " + end);
            }
            add(take());
            boolean ended = length - from >= last;
            for (int i = 0; ended && i < last; i++) {
                ended = text[length - last + i] == end.charAt(i);
            }
            if (ended) {
                length = keep ? length - last : from;
                return;
            }
            if (!keep && length - from >= 128) {
                System.arraycopy(text, length - last, text, from, last);
                length = from + last;
            }
        }
    }

    private void expect(String s) throws IOException, SAXException {
        for (int i = 0; i < s.length(); i++) {
            if (next != s.charAt(i)) {
                fail("no " + s);
            }
            take();
        }
    }

    private void skipSpace() throws IOException {
        while (space(next)) {
            take();
        }
    }

    private static boolean space(int c) {
        return c == ' ' || c == '\n' || c == '\t' || c == '\r';
    }

    // The next character, with every line's end as \n
    private int take() throws IOException {
        int c = next;
        next = in.read();
        if (c == '\r') {
            if (next == '\n') {
                next = in.read();
            }
            c = '\n';
        }
        if (c == '\n') {
            line++;
            column = 1;
        } else {
            column++;
        }
        return c;
    }

    private void add(int c) {
        if (length == text.length) {
            char[] more = new char[length * 2];
            System.arraycopy(text, 0, more, 0, length);
            text = more;
        }
        text[length++] = (char) c;
    }

    private void flush() throws SAXException {
        if (length > 0) {
            int n = length;
            length = 0;
            content.characters(text, 0, n);
        }
    }

    private void fail(String why) throws SAXException {
        SAXParseException e = new SAXParseException(why + ", line " + line, this);
        if (errors != null) {
            errors.fatalError(e);
        }
        throw e;
    }

    private static int find(Vector pairs, String name) {
        for (int i = 0; i < pairs.size(); i += 2) {
            if (pairs.elementAt(i).equals(name)) {
                return i;
            }
        }
        return -1;
    }

    public XMLReader getXMLReader() {
        return this;
    }

    public boolean isNamespaceAware() {
        return namespaces;
    }

    public boolean isValidating() {
        return false;
    }

    public boolean getFeature(String name) throws SAXNotRecognizedException {
        if (NAMESPACES.equals(name)) {
            return namespaces;
        }
        if (PREFIXES.equals(name)) {
            return !namespaces;
        }
        throw new SAXNotRecognizedException(name);
    }

    public void setFeature(String name, boolean value) throws SAXNotRecognizedException, SAXNotSupportedException {
        if (NAMESPACES.equals(name)) {
            namespaces = value;
        } else if (!PREFIXES.equals(name)) {
            throw new SAXNotRecognizedException(name);
        } else if (value == namespaces) {
            throw new SAXNotSupportedException(name);
        }
    }

    public Object getProperty(String name) throws SAXNotRecognizedException {
        throw new SAXNotRecognizedException(name);
    }

    public void setProperty(String name, Object value) throws SAXNotRecognizedException {
        throw new SAXNotRecognizedException(name);
    }

    public void setEntityResolver(EntityResolver resolver) {
        this.resolver = resolver;
    }

    public EntityResolver getEntityResolver() {
        return resolver;
    }

    public void setDTDHandler(DTDHandler handler) {
        types = handler;
    }

    public DTDHandler getDTDHandler() {
        return types;
    }

    public void setContentHandler(ContentHandler handler) {
        content = handler != null ? handler : new DefaultHandler();
    }

    public ContentHandler getContentHandler() {
        return content;
    }

    public void setErrorHandler(ErrorHandler handler) {
        errors = handler;
    }

    public ErrorHandler getErrorHandler() {
        return errors;
    }

    public int getLength() {
        return attributes.size() / 2;
    }

    private String attribute(int index, int what) {
        return index < 0 || index >= getLength() ? null : (String) attributes.elementAt(index * 2 + what);
    }

    public String getURI(int index) {
        String name = attribute(index, 0);
        return name == null ? null : address(name, false);
    }

    public String getLocalName(int index) {
        String name = attribute(index, 0);
        return name == null ? null : local(name);
    }

    public String getQName(int index) {
        return attribute(index, 0);
    }

    public String getType(int index) {
        return attribute(index, 0) == null ? null : "CDATA";
    }

    public String getValue(int index) {
        return attribute(index, 1);
    }

    public int getIndex(String uri, String localName) {
        for (int i = 0; i < getLength(); i++) {
            if (getLocalName(i).equals(localName) && getURI(i).equals(uri)) {
                return i;
            }
        }
        return -1;
    }

    public int getIndex(String qName) {
        int at = find(attributes, qName);
        return at < 0 ? -1 : at / 2;
    }

    public String getType(String uri, String localName) {
        return getType(getIndex(uri, localName));
    }

    public String getType(String qName) {
        return getType(getIndex(qName));
    }

    public String getValue(String uri, String localName) {
        return getValue(getIndex(uri, localName));
    }

    public String getValue(String qName) {
        return getValue(getIndex(qName));
    }

    public String getPublicId() {
        return source.getPublicId();
    }

    public String getSystemId() {
        return source.getSystemId();
    }

    public int getLineNumber() {
        return line;
    }

    public int getColumnNumber() {
        return column;
    }
}
