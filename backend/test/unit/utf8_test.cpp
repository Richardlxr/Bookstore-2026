#include "utf-8/utf-8.h"

#include <gtest/gtest.h>
#include <string>

namespace {

// ==================== Code Point Classification (Unicode 18.0.0) ====================

TEST(Utf8Test, ValidAsciiAndFiveAllowedSymbols) {
    // Visible ASCII excluding '"'.
    EXPECT_TRUE(utf_8::is_valid_code_point('!'));
    EXPECT_TRUE(utf_8::is_valid_code_point('0'));
    EXPECT_TRUE(utf_8::is_valid_code_point('A'));
    EXPECT_TRUE(utf_8::is_valid_code_point('~'));

    // Disallowed ASCII: double quote and control characters.
    EXPECT_FALSE(utf_8::is_valid_code_point('"'));
    EXPECT_FALSE(utf_8::is_valid_code_point(0x0000));
    EXPECT_FALSE(utf_8::is_valid_code_point(0x0009));
    EXPECT_FALSE(utf_8::is_valid_code_point(0x001F));
    EXPECT_FALSE(utf_8::is_valid_code_point(0x007F));

    // The 5 allowed special symbols specified in docs/bonus.md.
    EXPECT_TRUE(utf_8::is_valid_code_point(0x00B7)); // ·
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2014)); // —
    EXPECT_TRUE(utf_8::is_valid_code_point(0xFF08)); // （
    EXPECT_TRUE(utf_8::is_valid_code_point(0xFF09)); // ）
    EXPECT_TRUE(utf_8::is_valid_code_point(0xFF1A)); // ：
}

TEST(Utf8Test, Unicode18HanIdeographsBlocks) {
    // BMP Han blocks.
    EXPECT_TRUE(utf_8::is_valid_code_point(0x3400)); // Extension A start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x4DBF)); // Extension A end
    EXPECT_TRUE(utf_8::is_valid_code_point(0x4E00)); // URO start ('一')
    EXPECT_TRUE(utf_8::is_valid_code_point(0x4E09)); // '三'
    EXPECT_TRUE(utf_8::is_valid_code_point(0x9FFF)); // URO end
    EXPECT_TRUE(utf_8::is_valid_code_point(0xF900)); // CJK Compatibility Ideographs start
    EXPECT_TRUE(utf_8::is_valid_code_point(0xFAFF)); // CJK Compatibility Ideographs end

    // SIP (Plane 2) Han blocks.
    EXPECT_TRUE(utf_8::is_valid_code_point(0x20000)); // Extension B start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2A6DF)); // Extension B end
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2A700)); // Extension C start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2B740)); // Extension D start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2B820)); // Extension E start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2CEB0)); // Extension F start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2EBF0)); // Extension I start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2EE5F)); // Extension I end
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2F800)); // CJK Compatibility Supplement start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x2FA1F)); // CJK Compatibility Supplement end

    // TIP (Plane 3) Han blocks including Extension G ('𰻝'), H, and Unicode 18.0 Extension J.
    EXPECT_TRUE(utf_8::is_valid_code_point(0x30000)); // Extension G start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x30EDD)); // '𰻝' (biang, Extension G)
    EXPECT_TRUE(utf_8::is_valid_code_point(0x31350)); // Extension H start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x323AF)); // Extension H end
    EXPECT_TRUE(utf_8::is_valid_code_point(0x323B0)); // Extension J start
    EXPECT_TRUE(utf_8::is_valid_code_point(0x3347F)); // Extension J end
}

TEST(Utf8Test, RejectsNonHanAndDisallowedPunctuationCodePoints) {
    // Non-Han scripts (Latin extended, Greek, Cyrillic, Japanese kana, Korean Hangul).
    EXPECT_FALSE(utf_8::is_valid_code_point(0x00E9)); // é
    EXPECT_FALSE(utf_8::is_valid_code_point(0x03B1)); // α
    EXPECT_FALSE(utf_8::is_valid_code_point(0x042F)); // Я
    EXPECT_FALSE(utf_8::is_valid_code_point(0x3042)); // あ (Hiragana)
    EXPECT_FALSE(utf_8::is_valid_code_point(0x30A2)); // ア (Katakana)
    EXPECT_FALSE(utf_8::is_valid_code_point(0xAC00)); // 가 (Hangul)
    EXPECT_FALSE(utf_8::is_valid_code_point(0xD55C)); // 한 (Hangul)

    // Disallowed CJK punctuation and whitespace.
    EXPECT_FALSE(utf_8::is_valid_code_point(0x3000)); // Ideographic space
    EXPECT_FALSE(utf_8::is_valid_code_point(0x3001)); // 、
    EXPECT_FALSE(utf_8::is_valid_code_point(0x3002)); // 。
    EXPECT_FALSE(utf_8::is_valid_code_point(0x300A)); // 《
    EXPECT_FALSE(utf_8::is_valid_code_point(0x300B)); // 》
    EXPECT_FALSE(utf_8::is_valid_code_point(0x201C)); // “
    EXPECT_FALSE(utf_8::is_valid_code_point(0x201D)); // ”
    EXPECT_FALSE(utf_8::is_valid_code_point(0xFF01)); // ！
    EXPECT_FALSE(utf_8::is_valid_code_point(0xFF0C)); // ，
    EXPECT_FALSE(utf_8::is_valid_code_point(0xFF1F)); // ？

    // Emoji, gaps between blocks, and out-of-range code points.
    EXPECT_FALSE(utf_8::is_valid_code_point(0x1F600)); // 😀
    EXPECT_FALSE(utf_8::is_valid_code_point(0x2A6E0)); // Gap between Ext B and Ext C
    EXPECT_FALSE(utf_8::is_valid_code_point(0x33480)); // Just past Extension J
    EXPECT_FALSE(utf_8::is_valid_code_point(0x110000));
}

// ==================== UTF-8 Full String Validation ====================

TEST(Utf8Test, CheckStringValidInputs) {
    // 1-byte ASCII.
    EXPECT_NO_THROW(utf_8::check_string("C++Primer"));
    EXPECT_NO_THROW(utf_8::check_string("A~0!"));

    // 2-byte allowed symbol: '·' (U+00B7).
    EXPECT_NO_THROW(utf_8::check_string("\xC2\xB7"));

    // 3-byte BMP Han and allowed symbols ('—', '（', '）', '：').
    EXPECT_NO_THROW(utf_8::check_string("三体"));
    EXPECT_NO_THROW(utf_8::check_string("三体（精装）：地球往事—刘慈欣·著"));
    EXPECT_NO_THROW(utf_8::check_string("\xE3\x90\x80")); // U+3400 (Ext A)
    EXPECT_NO_THROW(utf_8::check_string("\xEF\xA4\x80")); // U+F900 (CJK Compat)

    // 4-byte SIP/TIP Han across Extension B, C, I, G ('𰻝'), H, and J.
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xA0\x80\x80")); // U+20000 (Ext B)
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xAA\x9C\x80")); // U+2A700 (Ext C)
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xAE\xAF\xB0")); // U+2EBF0 (Ext I)
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xB0\xBB\x9D")); // U+30EDD ('𰻝', Ext G)
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xB1\x8D\x90")); // U+31350 (Ext H)
    EXPECT_NO_THROW(utf_8::check_string("\xF0\xB2\x8E\xB0")); // U+323B0 (Ext J)
}

TEST(Utf8Test, CheckStringRejectsInvalidCharactersAndBrokenUtf8) {
    // Disallowed valid Unicode characters.
    EXPECT_ANY_THROW(utf_8::check_string("三体，典藏版"));         // Disallowed '，'
    EXPECT_ANY_THROW(utf_8::check_string("《三体》"));             // Disallowed '《'/'》'
    EXPECT_ANY_THROW(utf_8::check_string("こんにちは"));           // Japanese Hiragana
    EXPECT_ANY_THROW(utf_8::check_string("한국어"));               // Korean Hangul
    EXPECT_ANY_THROW(utf_8::check_string("Book\xF0\x9F\x98\x80")); // Emoji 😀
    EXPECT_ANY_THROW(utf_8::check_string("bad\"quote"));
    EXPECT_ANY_THROW(utf_8::check_string("bad\tchar"));

    // Truncated multi-byte sequences at end of string.
    EXPECT_ANY_THROW(utf_8::check_string("\xC2"));
    EXPECT_ANY_THROW(utf_8::check_string("\xE4\xB8"));
    EXPECT_ANY_THROW(utf_8::check_string("\xF0\xB0\xBB"));

    // Bad continuation bytes inside multi-byte sequences.
    EXPECT_ANY_THROW(utf_8::check_string("\xC2\x41"));
    EXPECT_ANY_THROW(utf_8::check_string("\xE4\x20\x89"));
    EXPECT_ANY_THROW(utf_8::check_string("\xF0\xB0\xBB\x20"));

    // Stray continuation and invalid lead bytes.
    EXPECT_ANY_THROW(utf_8::check_string("\x80"));
    EXPECT_ANY_THROW(utf_8::check_string("\xBF"));
    EXPECT_ANY_THROW(utf_8::check_string("\xFF"));

    // Overlong encodings (including overlong forms of otherwise-allowed '/' and '·').
    EXPECT_ANY_THROW(utf_8::check_string("\xC0\xAF"));         // 2-byte overlong '/'
    EXPECT_ANY_THROW(utf_8::check_string("\xC1\xBF"));         // 2-byte overlong 0x7F
    EXPECT_ANY_THROW(utf_8::check_string("\xE0\x80\xAF"));     // 3-byte overlong '/'
    EXPECT_ANY_THROW(utf_8::check_string("\xE0\x82\xB7"));     // 3-byte overlong '·'
    EXPECT_ANY_THROW(utf_8::check_string("\xF0\x80\x80\xAF")); // 4-byte overlong '/'

    // UTF-16 surrogate halves (U+D800..U+DFFF) and code points above U+10FFFF.
    EXPECT_ANY_THROW(utf_8::check_string("\xED\xA0\x80"));     // U+D800
    EXPECT_ANY_THROW(utf_8::check_string("\xED\xBF\xBF"));     // U+DFFF
    EXPECT_ANY_THROW(utf_8::check_string("\xF4\x90\x80\x80")); // U+110000
    EXPECT_ANY_THROW(utf_8::check_string("\xF5\x80\x80\x80"));

    // Embedded NUL byte inside string.
    EXPECT_ANY_THROW(utf_8::check_string(std::string("三\0体", 7)));
}

} // namespace
