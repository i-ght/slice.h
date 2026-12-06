#include "slice.h"

#include <assert.h>
#include <stdio.h>

static void test_construct(void)
{
    const char* text = "hello";

    const struct Slice s = slice_construct(text, 3);
    assert(s.data == text);
    assert(s.length == 3);

    const struct Slice empty = slice_construct(NULL, 0);
    assert(empty.data == NULL);
    assert(empty.length == 0);

    const struct Slice s0 = slice_construct0(text);
    assert(s0.data == text);
    assert(s0.length == 5);
    assert(slice_construct0("").length == 0);
}

static void test_construct_from_array(void)
{
    const char* input[] = {"a", "bc", ""};
    struct Slice output[3];

    slice_construct_from_array0(input, 3, output);
    for (uint32_t i = 0; i < 3; i++) {
        assert(output[i].data == input[i]);
        assert(output[i].length == strlen(input[i]));
    }

    output[0] = slice_construct0("untouched");
    slice_construct_from_array0(input, 0, output);
    assert(output[0].length == 9);
}

static void test_options(void)
{
    const struct Slice s = slice_construct0("hello");

    const struct OptionSlice some_slice = option_slice_some(s);
    assert(some_slice.some);
    assert(some_slice.value.data == s.data);
    assert(some_slice.value.length == s.length);

    const struct OptionSlice none_slice = option_slice_none();
    assert(!none_slice.some);
    assert(none_slice.value.data == NULL);
    assert(none_slice.value.length == 0);

    const struct OptionU64 some_u64 = option_u64_some(0);
    assert(some_u64.some);
    assert(some_u64.value == 0);
    assert(option_u64_some(UINT64_MAX).value == UINT64_MAX);

    assert(!option_u64_none().some);
}

static void test_mut_construct(void)
{
    char buffer[8] = "abc";

    const struct SliceMut s = slice_mut_construct(buffer, 3, sizeof(buffer));
    assert(s.data == buffer);
    assert(s.length == 3);
    assert(s.capacity == sizeof(buffer));

    const struct Slice view = slice_mut_as_slice(s);
    assert(view.data == buffer);
    assert(view.length == 3);
}

static void test_take(void)
{
    const struct Slice s = slice_construct0("hello");

    const struct Slice head = slice_take(s, 2);
    assert(head.data == s.data);
    assert(head.length == 2);

    assert(slice_take(s, 0).length == 0);
    assert(slice_take(s, s.length).length == s.length);

    /* Lengths past 32 bits survive; the data is never read. */
    const uint64_t big = 1ULL << 33;
    assert(slice_take(slice_construct("x", big), big).length == big);
}

static void test_drop(void)
{
    const struct Slice s = slice_construct0("hello");

    const struct Slice tail = slice_drop(s, 2);
    assert(tail.data == s.data + 2);
    assert(tail.length == 3);

    assert(slice_drop(s, 0).length == s.length);
    assert(slice_drop(s, s.length).length == 0);

    /* Index and length past 32 bits survive; the data is never read. */
    const uint64_t big = 1ULL << 33;
    assert(slice_drop(slice_construct("x", big + 5), 5).length == big);
    assert(slice_drop(slice_construct("x", big + 5), big).length == 5);
}

static void test_subslice(void)
{
    const struct Slice s = slice_construct0("hello world");

    const struct Slice sub = slice_subslice(s, 6, 11);
    assert(sub.data == s.data + 6);
    assert(sub.length == 5);

    assert(slice_subslice(s, 0, s.length).length == s.length);
    assert(slice_subslice(s, 3, 3).length == 0);
    assert(slice_subslice(s, s.length, s.length).length == 0);
    assert(slice_subslice(option_slice_none().value, 0, 0).length == 0);

    /* Values past 32 bits survive; the data is never read. */
    const uint64_t big = 1ULL << 33;
    assert(slice_subslice(slice_construct("x", big + 5), big, big + 5).length == 5);
}

static void test_substr(void)
{
    const struct Slice s = slice_construct0("hello world");

    const struct Slice sub = slice_substr(s, 6, 3);
    assert(sub.data == s.data + 6);
    assert(sub.length == 3);

    assert(slice_substr(s, 0, s.length).length == s.length);
    assert(slice_substr(s, 3, 0).length == 0);
    assert(slice_substr(s, s.length, 0).length == 0);
    assert(slice_substr(option_slice_none().value, 0, 0).length == 0);

    const uint64_t big = 1ULL << 33;
    assert(slice_substr(slice_construct("x", big + 5), big, 5).length == 5);
}

static void test_find(void)
{
    const struct Slice s = slice_construct0("hello world");

    const struct OptionSlice found = slice_find(s, slice_construct0("world"));
    assert(found.some);
    assert(found.value.data == s.data + 6);
    assert(found.value.length == 5);

    const struct OptionSlice found_cstr = slice_find_cstr(s, "o w");
    assert(found_cstr.some);
    assert(found_cstr.value.data == s.data + 4);
    assert(found_cstr.value.length == 3);

    assert(!slice_find(s, slice_construct0("nope")).some);
    assert(!slice_find_cstr(s, "nope").some);

    /* Empty needle gives an empty match at the start of haystack. */
    const struct OptionSlice empty = slice_find_cstr(s, "");
    assert(empty.some);
    assert(empty.value.data == s.data);
    assert(empty.value.length == 0);
    assert(slice_find_cstr(option_slice_none().value, "").some);

    /* Search stops at the slice bounds. */
    assert(!slice_find_cstr(slice_construct("abcdef", 3), "def").some);
}

static void test_index_of(void)
{
    const struct Slice s = slice_construct0("hello world");

    const struct OptionU64 found = slice_index_of(s, slice_construct0("world"));
    assert(found.some);
    assert(found.value == 6);

    assert(slice_index_of_cstr(s, "hello").value == 0);
    assert(slice_index_of_cstr(s, "o").value == 4); /* first match wins */
    assert(!slice_index_of_cstr(s, "nope").some);
    assert(!slice_index_of_cstr(s, "hello world!").some); /* longer than haystack */

    /* Empty needle matches at 0, even on an empty haystack. */
    const struct OptionU64 empty = slice_index_of_cstr(s, "");
    assert(empty.some && empty.value == 0);
    assert(slice_index_of_cstr(option_slice_none().value, "").some);
    assert(!slice_index_of_cstr(option_slice_none().value, "a").some);

    /* Search stops at the slice bounds, not at a null terminator. */
    assert(!slice_index_of_cstr(slice_construct("abcdef", 3), "def").some);
    assert(!slice_index_of_cstr(slice_construct("abcdef", 3), "cd").some);
    assert(slice_index_of(slice_construct("ab\0cd", 5), slice_construct("cd", 2)).value == 3);
    assert(slice_index_of_cstr(slice_construct("abcdef", 6), "def").value == 3);
    assert(slice_index_of(slice_construct0("abcdef"), slice_construct("cdXX", 2)).value == 2);
}

static void test_contains(void)
{
    const struct Slice s = slice_construct0("hello world");

    assert(slice_contains(s, slice_construct0("lo w")));
    assert(!slice_contains(s, slice_construct0("xyz")));
    assert(slice_contains_cstr(s, "lo w"));
    assert(!slice_contains_cstr(s, "xyz"));
    assert(slice_contains_cstr(s, ""));
}

static void assert_next(struct SliceSplit* split, const char* expected)
{
    const struct OptionSlice piece = slice_split_next(split);
    assert(piece.some);
    assert(piece.value.length == strlen(expected));
    assert(piece.value.length == 0 || memcmp(piece.value.data, expected, piece.value.length) == 0);
}

static void assert_done(struct SliceSplit* split)
{
    assert(!slice_split_next(split).some);
    assert(!slice_split_next(split).some); /* stays done */
}

static void test_split(void)
{
    const struct Slice s = slice_construct0("a,b,,c");

    struct SliceSplit split = slice_split_cstr(s, ",");
    const struct OptionSlice first = slice_split_next(&split);
    assert(first.value.data == s.data); /* pieces point into the input */
    assert_next(&split, "b");
    assert_next(&split, "");
    assert_next(&split, "c");
    assert_done(&split);

    split = slice_split(slice_construct0("a--b"), slice_construct0("--"));
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_done(&split);

    /* Delimiters at the edges give empty pieces. */
    split = slice_split_cstr(slice_construct0(",a,"), ",");
    assert_next(&split, "");
    assert_next(&split, "a");
    assert_next(&split, "");
    assert_done(&split);

    split = slice_split_cstr(slice_construct0("abc"), ",");
    assert_next(&split, "abc");
    assert_done(&split);

    split = slice_split_cstr(slice_construct0(""), ",");
    assert_next(&split, "");
    assert_done(&split);

    split = slice_split_cstr(option_slice_none().value, ",");
    assert_next(&split, "");
    assert_done(&split);

    /* Stops at the slice bounds. */
    split = slice_split_cstr(slice_construct("a,b,c", 3), ",");
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_done(&split);
}

static void test_rsplit(void)
{
    struct SliceSplit split = slice_rsplit_cstr(slice_construct0("a,b,,c"), ",");
    assert_next(&split, "c");
    assert_next(&split, "");
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);

    split = slice_rsplit(slice_construct0("a--b"), slice_construct0("--"));
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);

    split = slice_rsplit_cstr(slice_construct0(",a,"), ",");
    assert_next(&split, "");
    assert_next(&split, "a");
    assert_next(&split, "");
    assert_done(&split);

    split = slice_rsplit_cstr(option_slice_none().value, ",");
    assert_next(&split, "");
    assert_done(&split);

    /* Overlapping matches are taken from the end. */
    split = slice_rsplit_cstr(slice_construct0("aaa"), "aa");
    assert_next(&split, "");
    assert_next(&split, "a");
    assert_done(&split);

    /* Stops at the slice bounds. */
    split = slice_rsplit_cstr(slice_construct("a,b,c", 3), ",");
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);
}

static void test_splitn(void)
{
    const struct Slice s = slice_construct0("a,b,c");

    struct SliceSplit split = slice_splitn_cstr(s, ",", 2);
    assert_next(&split, "a");
    assert_next(&split, "b,c");
    assert_done(&split);

    split = slice_splitn(s, slice_construct0(","), 1);
    assert_next(&split, "a,b,c");
    assert_done(&split);

    split = slice_splitn_cstr(s, ",", 0);
    assert_done(&split);

    split = slice_splitn_cstr(s, ",", 3);
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_next(&split, "c");
    assert_done(&split);

    split = slice_splitn_cstr(s, ",", 10);
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_next(&split, "c");
    assert_done(&split);
}

static void test_rsplitn(void)
{
    const struct Slice s = slice_construct0("a,b,c");

    struct SliceSplit split = slice_rsplitn_cstr(s, ",", 2);
    assert_next(&split, "c");
    assert_next(&split, "a,b");
    assert_done(&split);

    split = slice_rsplitn(s, slice_construct0(","), 1);
    assert_next(&split, "a,b,c");
    assert_done(&split);

    split = slice_rsplitn_cstr(s, ",", 0);
    assert_done(&split);

    split = slice_rsplitn_cstr(s, ",", 10);
    assert_next(&split, "c");
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);
}

static void test_split_remove_empty(void)
{
    const struct Slice s = slice_construct0(",,a,,b,,");

    struct SliceSplit split = slice_split_remove_empty_cstr(s, ",");
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_done(&split);

    split = slice_split_remove_empty(s, slice_construct0(","));
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_done(&split);

    split = slice_split_remove_empty(slice_construct0("--a----b"), slice_construct0("--"));
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_done(&split);

    split = slice_rsplit_remove_empty_cstr(s, ",");
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);

    split = slice_rsplit_remove_empty(s, slice_construct0(","));
    assert_next(&split, "b");
    assert_next(&split, "a");
    assert_done(&split);

    /* Nothing but delimiters, or nothing at all, yields no pieces. */
    split = slice_split_remove_empty_cstr(slice_construct0(",,,"), ",");
    assert_done(&split);
    split = slice_rsplit_remove_empty_cstr(slice_construct0(",,,"), ",");
    assert_done(&split);
    split = slice_split_remove_empty_cstr(slice_construct0(""), ",");
    assert_done(&split);
    split = slice_rsplit_remove_empty_cstr(option_slice_none().value, ",");
    assert_done(&split);

    /* Stops at the slice bounds. */
    split = slice_split_remove_empty_cstr(slice_construct(",a,,b", 3), ",");
    assert_next(&split, "a");
    assert_done(&split);
}

static void test_splitn_remove_empty(void)
{
    const struct Slice s = slice_construct0(",,a,,b,,c,,");

    /* Empties don't count toward n, and the remainder loses its leading delimiters. */
    struct SliceSplit split = slice_splitn_remove_empty_cstr(s, ",", 2);
    assert_next(&split, "a");
    assert_next(&split, "b,,c,,");
    assert_done(&split);

    split = slice_splitn_remove_empty(s, slice_construct0(","), 1);
    assert_next(&split, "a,,b,,c,,");
    assert_done(&split);

    split = slice_splitn_remove_empty_cstr(s, ",", 0);
    assert_done(&split);

    split = slice_splitn_remove_empty_cstr(s, ",", 10);
    assert_next(&split, "a");
    assert_next(&split, "b");
    assert_next(&split, "c");
    assert_done(&split);

    split = slice_rsplitn_remove_empty_cstr(s, ",", 2);
    assert_next(&split, "c");
    assert_next(&split, ",,a,,b");
    assert_done(&split);

    split = slice_rsplitn_remove_empty(s, slice_construct0(","), 1);
    assert_next(&split, ",,a,,b,,c");
    assert_done(&split);

    split = slice_rsplitn_remove_empty_cstr(s, ",", 0);
    assert_done(&split);

    /* A remainder of only delimiters is empty, so it isn't yielded. */
    split = slice_splitn_remove_empty_cstr(slice_construct0("a,,"), ",", 2);
    assert_next(&split, "a");
    assert_done(&split);
    split = slice_rsplitn_remove_empty_cstr(slice_construct0(",,a"), ",", 2);
    assert_next(&split, "a");
    assert_done(&split);
}

static void assert_slice_is(const struct Slice slice, const char* expected)
{
    assert(slice.length == strlen(expected));
    assert(slice.length == 0 || memcmp(slice.data, expected, slice.length) == 0);
}

static void test_trim(void)
{
    const struct Slice s = slice_construct0(" \t\n\v\f\r a b \r\f\v\n\t ");

    assert_slice_is(slice_trim(s), "a b");
    assert_slice_is(slice_triml(s), "a b \r\f\v\n\t ");
    assert_slice_is(slice_trimr(s), " \t\n\v\f\r a b");
    assert(slice_trim(s).data == s.data + 7); /* points into the input */

    assert_slice_is(slice_trim(slice_construct0("abc")), "abc");
    assert_slice_is(slice_trim(slice_construct0("   ")), "");
    assert_slice_is(slice_triml(slice_construct0("   ")), "");
    assert_slice_is(slice_trimr(slice_construct0("   ")), "");
    assert_slice_is(slice_trim(slice_construct0("")), "");
    assert_slice_is(slice_trim(option_slice_none().value), "");
    assert_slice_is(slice_triml(option_slice_none().value), "");
    assert_slice_is(slice_trimr(option_slice_none().value), "");

    /* Stops at the slice bounds, and leaves non-ASCII bytes alone. */
    assert_slice_is(slice_trimr(slice_construct("ab  cd", 4)), "ab");
    assert_slice_is(slice_trim(slice_construct0("\xC2\xA0x\xC2\xA0")), "\xC2\xA0x\xC2\xA0");
}

static void test_equal(void)
{
    const struct Slice s = slice_construct0("hello");
    const struct Slice none = option_slice_none().value;

    assert(slice_equal(s, slice_construct0("hello")));
    assert(!slice_equal(s, slice_construct0("hellO")));
    assert(!slice_equal(s, slice_construct0("hell")));
    assert(!slice_equal(s, slice_construct0("hello!")));
    assert(slice_equal_cstr(s, "hello"));
    assert(!slice_equal_cstr(s, "help!"));

    /* Compares the slice's bytes, not up to a null terminator. */
    assert(slice_equal_cstr(slice_construct("hello", 3), "hel"));
    assert(!slice_equal_cstr(slice_construct("a\0b", 3), "a"));

    assert(slice_equal(none, none));
    assert(slice_equal(none, slice_construct0("")));
    assert(slice_equal_cstr(none, ""));
    assert(!slice_equal_cstr(none, "a"));
}

static void test_compare(void)
{
    const struct Slice a = slice_construct0("abc");
    const struct Slice none = option_slice_none().value;

    assert(slice_compare(a, slice_construct0("abc")) == 0);
    assert(slice_compare(a, slice_construct0("abd")) < 0);
    assert(slice_compare(slice_construct0("abd"), a) > 0);

    /* A prefix sorts first. */
    assert(slice_compare(a, slice_construct0("abcd")) < 0);
    assert(slice_compare(slice_construct0("abcd"), a) > 0);

    /* Content outranks length. */
    assert(slice_compare(slice_construct0("b"), a) > 0);

    /* Bytes compare as unsigned, even where char is signed. */
    assert(slice_compare(slice_construct0("\xFF"), slice_construct0("a")) > 0);

    assert(slice_compare_cstr(a, "abc") == 0);
    assert(slice_compare_cstr(a, "abd") < 0);
    assert(slice_compare_cstr(a, "abb") > 0);

    assert(slice_compare(none, none) == 0);
    assert(slice_compare_cstr(none, "") == 0);
    assert(slice_compare_cstr(none, "a") < 0);
    assert(slice_compare(a, none) > 0);
}

static void test_starts_ends_with(void)
{
    const struct Slice s = slice_construct0("hello");
    const struct Slice none = option_slice_none().value;

    assert(slice_starts_with(s, slice_construct0("he")));
    assert(slice_starts_with_cstr(s, "hello"));
    assert(!slice_starts_with_cstr(s, "el"));
    assert(!slice_starts_with_cstr(s, "hello!"));
    assert(slice_starts_with_cstr(s, ""));
    assert(slice_starts_with(s, none));
    assert(slice_starts_with(none, none));
    assert(slice_starts_with_cstr(none, ""));
    assert(!slice_starts_with_cstr(none, "a"));

    assert(slice_ends_with(s, slice_construct0("lo")));
    assert(slice_ends_with_cstr(s, "hello"));
    assert(!slice_ends_with_cstr(s, "el"));
    assert(!slice_ends_with_cstr(s, "!hello"));
    assert(slice_ends_with_cstr(s, ""));
    assert(slice_ends_with(s, none));
    assert(slice_ends_with(none, none));
    assert(slice_ends_with_cstr(none, ""));
    assert(!slice_ends_with_cstr(none, "a"));

    /* Respects the slice bounds. */
    assert(slice_ends_with_cstr(slice_construct("hello", 3), "el"));
    assert(!slice_ends_with_cstr(slice_construct("hello", 3), "lo"));
    assert(!slice_starts_with_cstr(slice_construct("hello", 3), "hell"));
}

static void test_ignore_case(void)
{
    const struct Slice s = slice_construct0("Hello WORLD");
    const struct Slice none = option_slice_none().value;

    const struct OptionU64 index = slice_index_of_ignore_case(s, slice_construct0("world"));
    assert(index.some && index.value == 6);
    assert(slice_index_of_ignore_case_cstr(s, "hELLO").value == 0);
    assert(slice_index_of_ignore_case_cstr(s, "L").value == 2); /* first match wins */
    assert(!slice_index_of_ignore_case_cstr(s, "nope").some);
    assert(!slice_index_of_ignore_case_cstr(s, "hello world!").some);

    /* The result keeps haystack's text and case. */
    const struct OptionSlice found = slice_find_ignore_case_cstr(s, "world");
    assert(found.some);
    assert(found.value.data == s.data + 6);
    assert(slice_equal_cstr(found.value, "WORLD"));
    assert(slice_find_ignore_case(s, slice_construct0("HELLO")).some);
    assert(!slice_find_ignore_case_cstr(s, "nope").some);

    assert(slice_contains_ignore_case(s, slice_construct0("O w")));
    assert(!slice_contains_ignore_case(s, slice_construct0("xyz")));
    assert(slice_contains_ignore_case_cstr(s, "O W"));
    assert(!slice_contains_ignore_case_cstr(s, "xyz"));

    /* Empty needles match at 0, as in the case-sensitive versions. */
    assert(slice_index_of_ignore_case_cstr(s, "").value == 0);
    assert(slice_find_ignore_case_cstr(none, "").some);
    assert(!slice_contains_ignore_case_cstr(none, "a"));

    /* Stops at the slice bounds. */
    assert(!slice_contains_ignore_case_cstr(slice_construct("abcDEF", 3), "def"));

    /* Only letters fold: these pairs differ by the same bit that case does. */
    assert(!slice_contains_ignore_case_cstr(slice_construct0("@"), "`"));
    assert(!slice_contains_ignore_case_cstr(slice_construct0("["), "{"));

    /* Non-ASCII bytes must match exactly: É and é are different. */
    assert(slice_contains_ignore_case_cstr(slice_construct0("\xC3\x89"), "\xC3\x89"));
    assert(!slice_contains_ignore_case_cstr(slice_construct0("\xC3\x89"), "\xC3\xA9"));
}

static void test_comparison_ignore_case(void)
{
    const struct Slice s = slice_construct0("Hello");
    const struct Slice none = option_slice_none().value;

    assert(slice_equal_ignore_case(s, slice_construct0("hELLO")));
    assert(slice_equal_ignore_case_cstr(s, "HELLO"));
    assert(!slice_equal_ignore_case_cstr(s, "hell"));
    assert(!slice_equal_ignore_case_cstr(s, "help!"));
    assert(slice_equal_ignore_case(none, slice_construct0("")));
    assert(!slice_equal_ignore_case_cstr(slice_construct("a\0b", 3), "A"));

    assert(slice_compare_ignore_case(s, slice_construct0("hello")) == 0);
    assert(slice_compare_ignore_case_cstr(s, "HELP") < 0);
    assert(slice_compare_ignore_case_cstr(s, "HELL") > 0);
    assert(slice_compare_ignore_case_cstr(s, "hello!") < 0);
    assert(slice_compare_ignore_case_cstr(none, "") == 0);
    assert(slice_compare_ignore_case_cstr(none, "a") < 0);

    /* Orders as lowercase: Z folds to 0x7A, which sorts after _ at 0x5F. */
    assert(slice_compare_ignore_case_cstr(slice_construct0("Z"), "_") > 0);
    assert(slice_compare_cstr(slice_construct0("Z"), "_") < 0);

    /* Bytes compare as unsigned, even where char is signed. */
    assert(slice_compare_ignore_case_cstr(slice_construct0("\xFF"), "a") > 0);

    assert(slice_starts_with_ignore_case(s, slice_construct0("hE")));
    assert(slice_starts_with_ignore_case_cstr(s, "HELLO"));
    assert(!slice_starts_with_ignore_case_cstr(s, "EL"));
    assert(!slice_starts_with_ignore_case_cstr(s, "HELLO!"));
    assert(slice_starts_with_ignore_case(none, none));

    assert(slice_ends_with_ignore_case(s, slice_construct0("LO")));
    assert(slice_ends_with_ignore_case_cstr(s, "HELLO"));
    assert(!slice_ends_with_ignore_case_cstr(s, "EL"));
    assert(!slice_ends_with_ignore_case_cstr(s, "!HELLO"));
    assert(slice_ends_with_ignore_case(none, none));

    /* Non-ASCII bytes must match exactly. */
    assert(!slice_equal_ignore_case_cstr(slice_construct0("\xC3\x89"), "\xC3\xA9"));
}

static void test_to_integer(void)
{
    assert(slice_to_i8(slice_construct0("127")).value == 127);
    assert(slice_to_i8(slice_construct0("-128")).value == -128);
    assert(!slice_to_i8(slice_construct0("128")).some);
    assert(!slice_to_i8(slice_construct0("-129")).some);

    assert(slice_to_i16(slice_construct0("32767")).value == INT16_MAX);
    assert(slice_to_i16(slice_construct0("-32768")).value == INT16_MIN);
    assert(!slice_to_i16(slice_construct0("32768")).some);
    assert(!slice_to_i16(slice_construct0("-32769")).some);

    assert(slice_to_i32(slice_construct0("2147483647")).value == INT32_MAX);
    assert(slice_to_i32(slice_construct0("-2147483648")).value == INT32_MIN);
    assert(!slice_to_i32(slice_construct0("2147483648")).some);
    assert(!slice_to_i32(slice_construct0("-2147483649")).some);

    assert(slice_to_i64(slice_construct0("9223372036854775807")).value == INT64_MAX);
    assert(slice_to_i64(slice_construct0("-9223372036854775808")).value == INT64_MIN);
    assert(!slice_to_i64(slice_construct0("9223372036854775808")).some);
    assert(!slice_to_i64(slice_construct0("-9223372036854775809")).some);

    assert(slice_to_u8(slice_construct0("255")).value == UINT8_MAX);
    assert(!slice_to_u8(slice_construct0("256")).some);
    assert(slice_to_u16(slice_construct0("65535")).value == UINT16_MAX);
    assert(!slice_to_u16(slice_construct0("65536")).some);
    assert(slice_to_u32(slice_construct0("4294967295")).value == UINT32_MAX);
    assert(!slice_to_u32(slice_construct0("4294967296")).some);
    assert(slice_to_u64(slice_construct0("18446744073709551615")).value == UINT64_MAX);
    assert(!slice_to_u64(slice_construct0("18446744073709551616")).some);
    assert(!slice_to_u64(slice_construct0("99999999999999999999999")).some);

    /* Signs. */
    assert(slice_to_i32(slice_construct0("+5")).value == 5);
    assert(slice_to_u32(slice_construct0("+5")).value == 5);
    assert(slice_to_i32(slice_construct0("-0")).some);
    assert(!slice_to_u32(slice_construct0("-1")).some);
    assert(!slice_to_u32(slice_construct0("-0")).some);

    /* Leading zeros are fine, including past the type's digit count. */
    assert(slice_to_i8(slice_construct0("00000000127")).value == 127);

    /* The whole slice has to be a number. */
    const char* invalid[] = {"", "+", "-", "+-1", "--1", " 1", "1 ", "1a", "a1", "1.5", "0x10"};
    for (uint64_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        assert(!slice_to_i32(slice_construct0(invalid[i])).some);
        assert(!slice_to_u32(slice_construct0(invalid[i])).some);
    }
    assert(!slice_to_i32(option_slice_none().value).some);
    assert(!slice_to_i32(slice_construct("1\0", 2)).some);

    /* Stops at the slice bounds; this array has no null terminator. */
    const char digits[3] = {'1', '2', '3'};
    assert(slice_to_i32(slice_construct(digits, 3)).value == 123);
    assert(slice_to_i32(slice_construct("123456", 3)).value == 123);
}

static void test_to_float(void)
{
    assert(slice_to_f64(slice_construct0("1.5")).value == 1.5);
    assert(slice_to_f64(slice_construct0("-2.5e2")).value == -250.0);
    assert(slice_to_f64(slice_construct0("+1E3")).value == 1000.0);
    assert(slice_to_f64(slice_construct0(".5")).value == 0.5);
    assert(slice_to_f64(slice_construct0("5.")).value == 5.0);
    assert(slice_to_f64(slice_construct0("7")).value == 7.0);
    assert(slice_to_f32(slice_construct0("1.5")).value == 1.5f);
    assert(slice_to_f32(slice_construct0("-0.25")).value == -0.25f);

    const char* invalid[] = {
        "", "+", "-", ".", "+.", "e5", ".e5", "1e", "1e+", "1e-", "1.5.5", "1e5e5",
        " 1", "1 ", "1f", "inf", "-inf", "nan", "infinity", "0x10", "0x1p3", "1,5"
    };
    for (uint64_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        assert(!slice_to_f64(slice_construct0(invalid[i])).some);
        assert(!slice_to_f32(slice_construct0(invalid[i])).some);
    }
    assert(!slice_to_f64(option_slice_none().value).some);
    assert(!slice_to_f64(slice_construct("1\0", 2)).some);

    /* Overflow is None; underflow is not. */
    assert(!slice_to_f64(slice_construct0("1e400")).some);
    assert(!slice_to_f64(slice_construct0("-1e400")).some);
    assert(slice_to_f64(slice_construct0("1e308")).some);
    assert(slice_to_f64(slice_construct0("1e-400")).some);
    assert(!slice_to_f32(slice_construct0("1e39")).some);
    assert(!slice_to_f32(slice_construct0("-1e39")).some);
    assert(slice_to_f32(slice_construct0("1e38")).some);
    assert(slice_to_f32(slice_construct0("1e-50")).some);

    /* Stops at the slice bounds; this array has no null terminator. */
    const char digits[3] = {'1', '.', '5'};
    assert(slice_to_f64(slice_construct(digits, 3)).value == 1.5);
    assert(slice_to_f64(slice_construct("1.5e3", 3)).value == 1.5);

    /* The text limit is 127 bytes. */
    char zeros[128];
    memset(zeros, '0', sizeof(zeros));
    zeros[126] = '7';
    assert(slice_to_f64(slice_construct(zeros, 127)).value == 7.0);
    zeros[126] = '0';
    zeros[127] = '7';
    assert(!slice_to_f64(slice_construct(zeros, 128)).some);
}

static void test_replace(void)
{
    char buffer[32];
    const struct Slice s = slice_construct0("a-b-c");

    const struct OptionSlice grown = slice_replace_cstr(s, "-", "--", buffer, sizeof(buffer));
    assert(grown.some);
    assert(grown.value.data == buffer);
    assert_slice_is(grown.value, "a--b--c");
    assert_slice_is(s, "a-b-c"); /* the input is untouched */

    assert_slice_is(slice_replace_cstr(s, "-", "", buffer, sizeof(buffer)).value, "abc");
    assert_slice_is(slice_replace_cstr(s, "-", "+", buffer, sizeof(buffer)).value, "a+b+c");
    assert_slice_is(slice_replace_cstr(s, "x", "y", buffer, sizeof(buffer)).value, "a-b-c");
    assert_slice_is(slice_replace(s, slice_construct0("a-"), slice_construct0(""), buffer, sizeof(buffer)).value, "b-c");

    /* Matches are non-overlapping, left to right, and aren't rescanned. */
    assert_slice_is(slice_replace_cstr(slice_construct0("aaa"), "aa", "b", buffer, sizeof(buffer)).value, "ba");
    assert_slice_is(slice_replace_cstr(slice_construct0("aa"), "a", "aa", buffer, sizeof(buffer)).value, "aaaa");

    /* Empty and bounded inputs. */
    assert_slice_is(slice_replace_cstr(option_slice_none().value, "a", "b", buffer, sizeof(buffer)).value, "");
    assert_slice_is(slice_replace_cstr(slice_construct("a-b-c", 3), "-", "+", buffer, sizeof(buffer)).value, "a+b");
    assert(slice_replace_cstr(slice_construct0("-"), "-", "", NULL, 0).some);

    /* The capacity must fit the result, and a failure writes nothing. */
    assert(slice_replace_cstr(s, "-", "--", buffer, 7).some);
    memset(buffer, '#', sizeof(buffer));
    assert(!slice_replace_cstr(s, "-", "--", buffer, 6).some);
    assert(buffer[0] == '#');

    assert(slice_replace_length_cstr(s, "-", "--").value == 7);
    assert(slice_replace_length_cstr(s, "-", "").value == 3);
    assert(slice_replace_length_cstr(s, "x", "yy").value == 5);
    assert(slice_replace_length(s, slice_construct0("a"), slice_construct0("zz")).value == 6);

    /* A length too large to represent is None, not a wrapped value; to is never read. */
    const struct Slice huge = slice_construct("x", 1ULL << 62);
    assert(!slice_replace_length(slice_construct0("aaa"), slice_construct0("a"), huge).some);
}

static void test_remove(void)
{
    char buffer[32];
    const struct Slice s = slice_construct0("a--b--c");

    assert_slice_is(slice_remove_cstr(s, "--", buffer, sizeof(buffer)).value, "abc");
    assert_slice_is(slice_remove(s, slice_construct0("-"), buffer, sizeof(buffer)).value, "abc");
    assert_slice_is(slice_remove_cstr(s, "x", buffer, sizeof(buffer)).value, "a--b--c");
    assert_slice_is(slice_remove_cstr(slice_construct0("aaa"), "a", buffer, sizeof(buffer)).value, "");
    assert_slice_is(s, "a--b--c");

    assert(slice_remove_cstr(s, "--", buffer, 3).some);
    assert(!slice_remove_cstr(s, "--", buffer, 2).some);
}

static void test_replace_mut(void)
{
    char buffer[16];

    memcpy(buffer, "a-b-c", 5);
    struct SliceMut s = slice_mut_construct(buffer, 5, sizeof(buffer));
    assert(slice_replace_mut_cstr(&s, "-", "---"));
    assert_slice_is(slice_mut_as_slice(s), "a---b---c");
    assert(s.data == buffer);

    /* Shrinking. */
    assert(slice_replace_mut_cstr(&s, "---", "+"));
    assert_slice_is(slice_mut_as_slice(s), "a+b+c");

    /* Same length. */
    assert(slice_replace_mut(&s, slice_construct0("+"), slice_construct0("=")));
    assert_slice_is(slice_mut_as_slice(s), "a=b=c");

    /* Growing with matches at both ends, to exactly the capacity. */
    memcpy(buffer, "xaxax", 5);
    s = slice_mut_construct(buffer, 5, 11);
    assert(slice_replace_mut_cstr(&s, "x", "yyy"));
    assert_slice_is(slice_mut_as_slice(s), "yyyayyyayyy");

    /* Too large: false, with the text left alone. */
    memcpy(buffer, "xaxax", 5);
    s = slice_mut_construct(buffer, 5, 10);
    assert(!slice_replace_mut_cstr(&s, "x", "yyy"));
    assert_slice_is(slice_mut_as_slice(s), "xaxax");
    assert(s.length == 5);

    /* Overlapping candidates resolve the same way as the immutable version. */
    memcpy(buffer, "aaa", 3);
    s = slice_mut_construct(buffer, 3, sizeof(buffer));
    assert(slice_replace_mut_cstr(&s, "aa", "bbbb"));
    assert_slice_is(slice_mut_as_slice(s), "bbbba");

    /* Empty buffers. */
    s = slice_mut_construct(NULL, 0, 0);
    assert(slice_replace_mut_cstr(&s, "a", "b"));
    assert(s.length == 0);
    assert(slice_mut_as_slice(s).length == 0);

    memcpy(buffer, "-", 1);
    s = slice_mut_construct(buffer, 1, 1);
    assert(slice_replace_mut_cstr(&s, "-", ""));
    assert(s.length == 0);
}

static void test_remove_mut(void)
{
    char buffer[16];

    memcpy(buffer, "a--b--c", 7);
    struct SliceMut s = slice_mut_construct(buffer, 7, 7);
    slice_remove_mut_cstr(&s, "--");
    assert_slice_is(slice_mut_as_slice(s), "abc");

    slice_remove_mut(&s, slice_construct0("x"));
    assert_slice_is(slice_mut_as_slice(s), "abc");

    slice_remove_mut(&s, slice_construct0("abc"));
    assert(s.length == 0);
}

static void test_slicef(void)
{
    char buffer[4];
    slicef(slice_construct0("abc"), buffer);
    assert(strcmp(buffer, "abc") == 0);

    char empty[1] = {'x'};
    slicef(option_slice_none().value, empty);
    assert(empty[0] == '\0');
}

int main(void)
{
    test_construct();
    test_construct_from_array();
    test_options();
    test_mut_construct();
    test_take();
    test_drop();
    test_subslice();
    test_substr();
    test_find();
    test_index_of();
    test_contains();
    test_equal();
    test_compare();
    test_starts_ends_with();
    test_ignore_case();
    test_comparison_ignore_case();
    test_to_integer();
    test_to_float();
    test_replace();
    test_remove();
    test_replace_mut();
    test_remove_mut();
    test_split();
    test_rsplit();
    test_splitn();
    test_rsplitn();
    test_split_remove_empty();
    test_splitn_remove_empty();
    test_trim();
    test_slicef();

    printf("OK\n");
    return 0;
}