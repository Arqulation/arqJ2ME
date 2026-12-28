/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.pim;

public interface Contact extends PIMItem {
    int ADDR = 100, BIRTHDAY = 101, CLASS = 102, EMAIL = 103, FORMATTED_ADDR = 104, FORMATTED_NAME = 105;
    int NAME = 106, NICKNAME = 107, NOTE = 108, ORG = 109, PHOTO = 110, PHOTO_URL = 111;
    int PUBLIC_KEY = 112, PUBLIC_KEY_STRING = 113, REVISION = 114, TEL = 115, TITLE = 116, UID = 117;
    int URL = 118;
    int ADDR_POBOX = 0, ADDR_EXTRA = 1, ADDR_STREET = 2, ADDR_LOCALITY = 3, ADDR_REGION = 4, ADDR_POSTALCODE = 5;
    int ADDR_COUNTRY = 6;
    int ATTR_ASST = 1, ATTR_AUTO = 2, ATTR_FAX = 4, ATTR_HOME = 8, ATTR_MOBILE = 16, ATTR_OTHER = 32;
    int ATTR_PAGER = 64, ATTR_PREFERRED = 128, ATTR_SMS = 256, ATTR_WORK = 512;
    int CLASS_CONFIDENTIAL = 200, CLASS_PRIVATE = 201, CLASS_PUBLIC = 202;
    int NAME_FAMILY = 0, NAME_GIVEN = 1, NAME_OTHER = 2, NAME_PREFIX = 3, NAME_SUFFIX = 4;

    int getPreferredIndex(int field);
}
