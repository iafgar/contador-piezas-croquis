// Standalone tests for big-dog-fw/deps/json.h. Deliberately does NOT include
// base.h/platform.h to verify the header has no project dependencies.

#define JSON_IMPLEMENTATION
#include "../code/big-dog-fw/deps/json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks = 0;
static int g_failures = 0;

#define Check(expr) \
    do { \
        g_checks += 1; \
        if(!(expr)) { \
            g_failures += 1; \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        } \
    } while(0)

typedef struct TestAlloc
{
    int allocs;
    int frees;
    size_t live_bytes;
} TestAlloc;

static void *
Test_Alloc(void *user, size_t size, size_t alignment)
{
    (void)alignment;
    TestAlloc *state = (TestAlloc *)user;
    void *ptr = malloc(size);
    if(ptr)
    {
        state->allocs += 1;
        state->live_bytes += size;
    }
    return ptr;
}

static void
Test_Free(void *user, void *ptr, size_t size)
{
    TestAlloc *state = (TestAlloc *)user;
    state->frees += 1;
    state->live_bytes -= size;
    free(ptr);
}

static json_allocator
Test_Allocator(TestAlloc *state)
{
    json_allocator alloc = {};
    alloc.user = state;
    alloc.alloc = Test_Alloc;
    alloc.free = Test_Free;
    return alloc;
}

typedef struct TestOut
{
    char data[8192];
    size_t len;
} TestOut;

static int
Test_Write(void *user, const char *data, size_t len)
{
    TestOut *out = (TestOut *)user;
    if(out->len + len >= sizeof(out->data)) return 0;
    memcpy(out->data + out->len, data, len);
    out->len += len;
    out->data[out->len] = '\0';
    return 1;
}

static void
Test_ValidParse(void)
{
    TestAlloc alloc_state = {};
    json_allocator alloc = Test_Allocator(&alloc_state);
    const char *text =
        "{\n"
        "  \"name\": \"Hola\\n\\u00f1and\\u00fa \\uD83D\\uDE00\",\n"
        "  \"int\": -42,\n"
        "  \"big\": 18446744073709551615,\n"
        "  \"double\": 1.5e2,\n"
        "  \"flag\": true,\n"
        "  \"none\": null,\n"
        "  \"arr\": [1, 2, \"three\"],\n"
        "  \"obj\": {\"x\": 7}\n"
        "}";

    json_document doc = {};
    json_error err = {};
    Check(json_parse(&doc, text, strlen(text), &alloc, &err));
    Check(err.code == JSON_OK); // untouched on success

    const json_value *root = json_document_root(&doc);
    Check(json_value_type(root) == JSON_TYPE_OBJECT);
    Check(json_object_count(root) == 8);

    const json_value *name = json_object_get(root, "name", 4);
    const char *str = NULL;
    size_t str_len = 0;
    Check(json_get_string(name, &str, &str_len));
    const char *expected_name = "Hola\n\xc3\xb1" "and\xc3\xba \xf0\x9f\x98\x80";
    Check(str_len == strlen(expected_name));
    Check(memcmp(str, expected_name, str_len) == 0);

    int64_t i = 0;
    uint64_t u = 0;
    double d = 0.0;
    int b = 0;
    Check(json_get_i64(json_object_get(root, "int", 3), &i) && i == -42);
    Check(json_get_u64(json_object_get(root, "big", 3), &u) && u == UINT64_C(18446744073709551615));
    Check(!json_get_i64(json_object_get(root, "big", 3), &i));
    Check(json_get_double(json_object_get(root, "double", 6), &d) && d == 150.0);
    Check(!json_get_i64(json_object_get(root, "double", 6), &i));
    Check(json_get_bool(json_object_get(root, "flag", 4), &b) && b == 1);
    Check(json_value_type(json_object_get(root, "none", 4)) == JSON_TYPE_NULL);

    const json_value *arr = json_object_get(root, "arr", 3);
    Check(json_value_type(arr) == JSON_TYPE_ARRAY && json_array_count(arr) == 3);
    Check(json_get_i64(json_array_get(arr, 0), &i) && i == 1);
    Check(json_get_string(json_array_get(arr, 2), &str, &str_len) && str_len == 5);
    Check(json_array_get(arr, 3) == NULL);

    const json_value *obj = json_object_get(root, "obj", 3);
    Check(json_get_i64(json_object_get(obj, "x", 1), &i) && i == 7);

    // Iteration preserves insertion order.
    json_string key = {};
    const json_value *first = json_object_get_index(root, 0, &key);
    Check(first == name && key.len == 4 && memcmp(key.data, "name", 4) == 0);

    json_document_destroy(&doc);
    Check(alloc_state.allocs > 0 && alloc_state.allocs == alloc_state.frees);
    Check(alloc_state.live_bytes == 0);
}

static void
Test_Errors(void)
{
    struct Case
    {
        const char *text;
        int code;
    } cases[] = {
        {"", JSON_ERROR_UNEXPECTED_END},
        {"{\"a\":1,}", JSON_ERROR_UNEXPECTED_CHAR},
        {"// comment\n1", JSON_ERROR_UNEXPECTED_CHAR},
        {"NaN", JSON_ERROR_UNEXPECTED_CHAR},
        {"01", JSON_ERROR_NUMBER},
        {"1.", JSON_ERROR_NUMBER},
        {"1e", JSON_ERROR_NUMBER},
        {"{\"a\":1,\"a\":2}", JSON_ERROR_DUPLICATE_KEY},
        {"[1 2]", JSON_ERROR_UNEXPECTED_CHAR},
        {"\"\\x\"", JSON_ERROR_STRING_ESCAPE},
        {"\"\\uD800\"", JSON_ERROR_STRING_ESCAPE},
        {"\"\\uDC00\"", JSON_ERROR_STRING_ESCAPE},
        {"\"line\nbreak\"", JSON_ERROR_STRING_CONTROL},
        {"\"\xC3\x28\"", JSON_ERROR_STRING_UTF8},
        {"\"\xF0\x9F\x98\x80\" extra", JSON_ERROR_TRAILING_DATA},
        {"true false", JSON_ERROR_TRAILING_DATA},
        {"[1,2", JSON_ERROR_UNEXPECTED_END},
        {"{\"a\" 1}", JSON_ERROR_UNEXPECTED_CHAR},
        {"-", JSON_ERROR_NUMBER},
        {"1e9999", JSON_ERROR_NUMBER},
    };

    for(size_t idx = 0; idx < sizeof(cases) / sizeof(cases[0]); idx += 1)
    {
        TestAlloc alloc_state = {};
        json_allocator alloc = Test_Allocator(&alloc_state);
        json_document doc = {};
        json_error err = {};
        int ok = json_parse(&doc, cases[idx].text, strlen(cases[idx].text), &alloc, &err);
        Check(!ok);
        Check(err.code == cases[idx].code);
        Check(alloc_state.allocs == alloc_state.frees && alloc_state.live_bytes == 0);
    }

    // Error position is 1-based line/column.
    TestAlloc state = {};
    json_allocator alloc = Test_Allocator(&state);
    json_document doc = {};
    json_error err = {};
    const char *text = "{\n  \"a\": 1,\n  \"b\": nope\n}";
    Check(!json_parse(&doc, text, strlen(text), &alloc, &err));
    Check(err.code == JSON_ERROR_UNEXPECTED_CHAR);
    Check(err.line == 3);
    Check(err.column == 8);
    Check(state.allocs == state.frees);
}

static void
Test_Depth(void)
{
    char deep[JSON_MAX_DEPTH * 2 + 8];
    size_t at = 0;
    for(int i = 0; i < JSON_MAX_DEPTH + 1; i += 1) deep[at++] = '[';
    for(int i = 0; i < JSON_MAX_DEPTH + 1; i += 1) deep[at++] = ']';
    deep[at] = '\0';

    TestAlloc alloc_state = {};
    json_allocator alloc = Test_Allocator(&alloc_state);
    json_document doc = {};
    json_error err = {};
    Check(!json_parse(&doc, deep, at, &alloc, &err));
    Check(err.code == JSON_ERROR_DEPTH);
    Check(alloc_state.allocs == alloc_state.frees);

    // Exactly JSON_MAX_DEPTH levels is fine.
    at = 0;
    for(int i = 0; i < JSON_MAX_DEPTH; i += 1) deep[at++] = '[';
    for(int i = 0; i < JSON_MAX_DEPTH; i += 1) deep[at++] = ']';
    deep[at] = '\0';
    TestAlloc alloc_state2 = {};
    alloc = Test_Allocator(&alloc_state2);
    Check(json_parse(&doc, deep, at, &alloc, NULL));
    json_document_destroy(&doc);
    Check(alloc_state2.allocs == alloc_state2.frees);
}

static void
Test_BomAndNul(void)
{
    TestAlloc state = {};
    json_allocator alloc = Test_Allocator(&state);
    const char bom_text[] = "\xEF\xBB\xBF{\"a\":\"x\\u0000y\"}";
    json_document doc = {};
    Check(json_parse(&doc, bom_text, sizeof(bom_text) - 1, &alloc, NULL));
    const json_value *root = json_document_root(&doc);
    const char *data = NULL;
    size_t len = 0;
    Check(json_get_string(json_object_get(root, "a", 1), &data, &len));
    Check(len == 3 && data[0] == 'x' && data[1] == '\0' && data[2] == 'y');
    json_document_destroy(&doc);
    Check(state.allocs == state.frees);
}

static void
Test_MutateAndWrite(void)
{
    TestAlloc state = {};
    json_allocator alloc = Test_Allocator(&state);
    const char *text = "{\n"
                       "  \"zeta\": \"keep me\",\n"
                       "  \"theme\": \"light\",\n"
                       "  \"extra\": {\"n\": 1.25}\n"
                       "}";
    json_document doc = {};
    json_error err = {};
    Check(json_parse(&doc, text, strlen(text), &alloc, &err));
    json_value *root = json_document_root_mut(&doc);

    json_value *new_theme = json_new_string(&doc, "dark", 4);
    Check(json_object_set(&doc, root, "theme", 5, new_theme));

    json_value *nested = json_new_object(&doc);
    Check(json_new_bool(&doc, 1) != NULL);
    Check(json_object_set(&doc, nested, "fresh", 5, json_new_bool(&doc, 1)));
    Check(json_object_set(&doc, root, "autosave", 8, nested));

    TestOut pretty = {};
    Check(json_write(root, Test_Write, &pretty, 2));
    Check(strstr(pretty.data, "\"zeta\": \"keep me\"") != NULL);
    Check(strstr(pretty.data, "\"theme\": \"dark\"") != NULL);
    Check(strstr(pretty.data, "\"extra\": {\n    \"n\": 1.25\n  }") != NULL);
    Check(strstr(pretty.data, "\"autosave\": {\n    \"fresh\": true\n  }") != NULL);
    // Order: zeta, theme, extra, autosave.
    Check(strstr(pretty.data, "zeta") < strstr(pretty.data, "theme"));
    Check(strstr(pretty.data, "theme") < strstr(pretty.data, "extra"));
    Check(strstr(pretty.data, "extra") < strstr(pretty.data, "autosave"));

    TestOut compact = {};
    Check(json_write(root, Test_Write, &compact, 0));
    Check(strstr(compact.data, "\"theme\":\"dark\"") != NULL);

    json_document doc2 = {};
    Check(json_parse(&doc2, pretty.data, pretty.len, &alloc, &err));
    const json_value *root2 = json_document_root(&doc2);
    const char *str = NULL;
    size_t len = 0;
    Check(json_get_string(json_object_get(root2, "zeta", 4), &str, &len) && len == 7);
    int b = 0;
    const json_value *auto2 = json_object_get(root2, "autosave", 8);
    Check(json_get_bool(json_object_get(auto2, "fresh", 5), &b) && b == 1);
    json_document_destroy(&doc2);

    // Escaping on write.
    json_document doc3 = {};
    Check(json_document_init(&doc3, &alloc));
    json_value *s = json_new_string(&doc3, "a\"b\\c\n\x01", 7);
    TestOut escaped = {};
    Check(json_write(s, Test_Write, &escaped, 0));
    Check(strcmp(escaped.data, "\"a\\\"b\\\\c\\n\\u0001\"") == 0);
    json_document_destroy(&doc3);

    json_document_destroy(&doc);
    Check(state.allocs > 0 && state.allocs == state.frees);
    Check(state.live_bytes == 0);
}

static void
Test_Integers(void)
{
    TestAlloc state = {};
    json_allocator alloc = Test_Allocator(&state);
    json_document doc = {};
    json_error err = {};
    const char *text = "[-9223372036854775808, 9223372036854775807, -0, 1e2]";
    Check(json_parse(&doc, text, strlen(text), &alloc, &err));
    const json_value *root = json_document_root(&doc);
    int64_t i = 0;
    uint64_t u = 0;
    Check(json_get_i64(json_array_get(root, 0), &i) && i == INT64_MIN);
    Check(json_get_i64(json_array_get(root, 1), &i) && i == INT64_MAX);
    Check(json_get_u64(json_array_get(root, 1), &u) && u == (uint64_t)INT64_MAX);
    Check(json_get_i64(json_array_get(root, 2), &i) && i == 0);
    Check(!json_get_u64(json_array_get(root, 2), &u));
    Check(!json_get_i64(json_array_get(root, 3), &i));
    json_document_destroy(&doc);
    Check(state.allocs == state.frees);
}

static void
Test_DefaultAllocator(void)
{
    json_document doc = {};
    json_error err = {};
    Check(json_parse(&doc, "{\"a\":[1,2,3]}", 13, NULL, &err));
    json_document_destroy(&doc);

    TestAlloc state = {};
    json_allocator alloc = Test_Allocator(&state);
    json_document doc2 = {};
    Check(json_parse(&doc2, "{\"a\":1}", 7, &alloc, &err));
    json_document_destroy(&doc2);
    Check(state.allocs == state.frees);
}

int
main(void)
{
    Test_ValidParse();
    Test_Errors();
    Test_Depth();
    Test_BomAndNul();
    Test_MutateAndWrite();
    Test_Integers();
    Test_DefaultAllocator();

    printf("json_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
