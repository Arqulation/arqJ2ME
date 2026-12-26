/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

import java.io.*;
import javax.xml.parsers.*;
import org.xml.sax.*;
import org.xml.sax.helpers.DefaultHandler;

// Reading XML
public class Markup extends DefaultHandler {
    private final StringBuffer text = new StringBuffer();   // a parser may give it in any pieces

    private final boolean namespaces;       // without them a desktop's gives attributes a local name, which it needn't

    Markup(boolean namespaces) {
        this.namespaces = namespaces;
    }

    // Any letter past ASCII as its number, as the consoles write them differently
    private static void say(String s) {
        StringBuffer b = new StringBuffer();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c < 127) {
                b.append(c);
            } else {
                b.append('{').append((int) c).append('}');
            }
        }
        System.out.println(b.toString());
    }

    private void flush() {
        if (text.length() > 0) {
            say("  text " + text.toString().replace('\n', '~'));
            text.setLength(0);
        }
    }

    public void startElement(String uri, String localName, String qName, Attributes a) {
        flush();
        say("  <" + qName + "|" + localName + "|" + uri);
        for (int i = 0; i < a.getLength(); i++) {
            say("    " + a.getQName(i) + "|" + (namespaces ? a.getLocalName(i) : "") + "|" + a.getURI(i) + "|" + a.getType(i) + "|" + a.getValue(i).replace('\n', '~'));
        }
        say("    " + a.getValue("x") + " " + a.getIndex("nothing") + " " + a.getValue(100) + " " + a.getValue("urn:b", "x"));
    }

    public void endElement(String uri, String localName, String qName) {
        flush();
        say("  >" + qName + "|" + localName + "|" + uri);
    }

    public void characters(char[] s, int start, int length) {
        text.append(s, start, length);
    }

    public void processingInstruction(String target, String data) {
        flush();
        say("  ?" + target + "|" + data);
    }

    public void startPrefixMapping(String prefix, String uri) {
        flush();
        say("  +" + prefix + "=" + uri);
    }

    public void endPrefixMapping(String prefix) {
        say("  -" + prefix);
    }

    public void startDocument() {
        say("  start");
    }

    public void endDocument() {
        say("  end");
    }

    public void fatalError(SAXParseException e) throws SAXException {
        flush();
        throw e;
    }

    static void read(String document, String encoding, boolean namespaces) throws Exception {
        SAXParserFactory factory = SAXParserFactory.newInstance();
        factory.setNamespaceAware(namespaces);
        factory.setValidating(false);
        SAXParser parser = factory.newSAXParser();
        try {
            if (encoding == null) {
                parser.parse(new InputSource(new InputStreamReader(new ByteArrayInputStream(document.getBytes("UTF-8")), "UTF-8")), new Markup(namespaces));
            } else {
                parser.parse(new ByteArrayInputStream(document.getBytes(encoding)), new Markup(namespaces));
            }
        } catch (SAXException e) {
            System.out.println("  refused");
        }
    }

    public static void main(String[] args) throws Exception {
        String[] documents = {
            "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<font linked=\"a.png\">\r\n  <char x='1' y=\"2\"/>\r<char\n x = '&lt;&#65;&#x42;&amp;&quot;'  />\n</font>\n",
            "<a>one &amp; two &#233; &#x1F600; &gt; ]] &apos;<![CDATA[<b>&amp;]]] ]]>three<!-- - no <c> --> four</a>",
            "<!-- first --><?go there now?><a><?x?><?y   z ?></a><!-- last --><?done yes?>",
            "<!DOCTYPE a [\n<!ELEMENT a ANY>\n<!-- ]> -->\n<!ENTITY who \"you &amp; me\">\n<!ENTITY all 'both: &who;'>\n<!ATTLIST a z CDATA #IMPLIED>\n]>\n<a z='&all;'>&all;!</a>",
            "<a xmlns='urn:a' xml:lang='en'><p:b xmlns:p='urn:b' p:x='1' x='2'><c/></p:b><d xmlns=''/></a>",
            "<a x='tab\there\nline'>\r\n\r\r\n</a>",
            "<\u00e9t\u00e9 \u0436='\u03c9'>\u00fc\u20ac</\u00e9t\u00e9>",
            "<a><b></a></b>", "<a>", "<a/><b/>", "<a x='1' x='2'/>", "<a x=1/>", "<a x='1'y='2'/>", "<a>&nothing;</a>", "<a>& b</a>", "<a x='<'/>", "text", "", "<a/>text",
            "<a>&#0;</a>", "<a><![CDATA[x]]</a>", "<a><!-- x</a>",
        };
        for (int i = 0; i < documents.length; i++) {
            System.out.println(i);
            read(documents[i], null, false);
            read(documents[i], "UTF-8", true);
        }
        System.out.println("encodings");
        read("<?xml version='1.0' encoding='ISO-8859-1'?><a>\u00e9\u00fc</a>", "ISO-8859-1", false);
        read("<?xml version='1.0' encoding='UTF-16'?><a>\u00e9\u20ac</a>", "UTF-16", false);
        read("\ufeff<a>\u20ac</a>", "UTF-8", false);
        StringBuffer big = new StringBuffer("<a>");
        for (int i = 0; i < 300; i++) {
            big.append("<b n='").append(i).append("'>").append(i * 7).append("</b>");
        }
        final int[] sum = new int[2];
        SAXParserFactory.newInstance().newSAXParser().parse(new ByteArrayInputStream(big.append("</a>").toString().getBytes()), new DefaultHandler() {
            public void startElement(String uri, String localName, String qName, Attributes a) {
                sum[0] += qName.equals("b") ? Integer.parseInt(a.getValue("n")) : 0;
                sum[1]++;
            }
        });
        System.out.println(sum[0] + " " + sum[1]);
    }
}
