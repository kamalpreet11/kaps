/* The JSON parser and writer. */
#include "check.h"
#include "json.h"

static kaps_json *parse(const char *text) {
  char err[64];
  return kaps_json_parse(text, strlen(text), err, sizeof err);
}

static int rejects(const char *text) {
  char err[64] = "";
  kaps_json *v = kaps_json_parse(text, strlen(text), err, sizeof err);
  int ok = v == NULL && err[0] != '\0';
  kaps_json_free(v);
  return ok;
}

int main(void) {
  kaps_json *v = parse(" {\"a\": 1, \"b\": [true, false, null], \"c\": {\"d\": \"e\"}, \"n\": -12.5e2} ");
  expect_true("an object with nesting parses", v != NULL);
  expect_int("the root is an object", kaps_json_type_of(v), KAPS_JSON_OBJECT);
  expect_int("the object has four keys", (long)kaps_json_count(v), 4);
  expect_str("keys keep their order", kaps_json_key_at(v, 2), "c");
  expect_near("a number reads as a double", kaps_json_number(kaps_json_get(v, "a"), 0), 1, 0);
  expect_near("negative numbers with fractions and exponents read", kaps_json_number(kaps_json_get(v, "n"), 0), -1250, 1e-9);
  const kaps_json *b = kaps_json_get(v, "b");
  expect_int("an array counts its items", (long)kaps_json_count(b), 3);
  expect_int("true reads as true", kaps_json_bool(kaps_json_at(b, 0), -1), 1);
  expect_int("false reads as false", kaps_json_bool(kaps_json_at(b, 1), -1), 0);
  expect_int("null has the null type", kaps_json_type_of(kaps_json_at(b, 2)), KAPS_JSON_NULL);
  expect_true("an index past the end is NULL", kaps_json_at(b, 3) == NULL);
  expect_str("nested lookups work", kaps_json_string(kaps_json_get(kaps_json_get(v, "c"), "d")), "e");
  expect_true("a missing key is NULL", kaps_json_get(v, "zz") == NULL);
  expect_near("a wrong type gives the fallback", kaps_json_number(kaps_json_get(v, "c"), 7), 7, 0);
  expect_true("readers accept NULL", kaps_json_string(NULL) == NULL && kaps_json_count(NULL) == 0);
  kaps_json_free(v);

  v = parse("\"tab\\t quote\\\" slash\\/ back\\\\ nl\\n \\u00e9\\u20ac \\ud83d\\ude00\"");
  expect_str("escapes, \\u sequences and surrogate pairs decode to UTF-8", kaps_json_string(v),
             "tab\t quote\" slash/ back\\ nl\n \xc3\xa9\xe2\x82\xac \xf0\x9f\x98\x80");
  kaps_json_free(v);

  v = parse("\"a\\u0000b\"");
  expect_int("a string keeps an escaped NUL in its length", (long)kaps_json_string_length(v), 3);
  kaps_json_free(v);

  v = parse("[]");
  expect_int("an empty array parses", (long)kaps_json_count(v), 0);
  kaps_json_free(v);
  v = parse("{\"k\":1,\"k\":2}");
  expect_near("a repeated key reads as its last value", kaps_json_number(kaps_json_get(v, "k"), 0), 2, 0);
  kaps_json_free(v);

  expect_true("truncated input is rejected", rejects("{\"a\": [1, 2"));
  expect_true("a truncated string is rejected", rejects("\"abc"));
  expect_true("a truncated escape is rejected", rejects("\"\\u12"));
  expect_true("a missing colon is rejected", rejects("{\"a\" 1}"));
  expect_true("a trailing comma is rejected", rejects("[1,2,]"));
  expect_true("text after the value is rejected", rejects("{} x"));
  expect_true("a bare word is rejected", rejects("nope"));
  expect_true("a leading zero is rejected", rejects("012"));
  expect_true("a raw control character in a string is rejected", rejects("\"a\nb\""));
  expect_true("a lone low surrogate is rejected", rejects("\"\\udc00\""));
  expect_true("empty input is rejected", rejects(""));

  char deep[300];
  memset(deep, '[', 200);
  memset(deep + 200, ']', 99);
  deep[299] = '\0';
  expect_true("nesting deeper than the limit is rejected", rejects(deep));

  /* The parser reads only `len` bytes: stop one short of a valid document. */
  char err[64];
  const char *doc = "[1,2]";
  kaps_json *cut = kaps_json_parse(doc, 4, err, sizeof err);
  expect_true("the parser never reads past len", cut == NULL);

  /* Writer, and a round trip through the parser. */
  kaps_buf out;
  kaps_buf_init(&out);
  kaps_json_writer w;
  kaps_jw_init(&w, &out);
  kaps_jw_begin_object(&w);
  kaps_jw_key(&w, "text");
  kaps_jw_string(&w, "line\none \"quoted\" \\ \x01 caf\xc3\xa9");
  kaps_jw_key(&w, "list");
  kaps_jw_begin_array(&w);
  kaps_jw_int(&w, 3);
  kaps_jw_number(&w, 2.5);
  kaps_jw_bool(&w, 1);
  kaps_jw_null(&w);
  kaps_jw_end_array(&w);
  kaps_jw_key(&w, "empty");
  kaps_jw_begin_object(&w);
  kaps_jw_end_object(&w);
  kaps_jw_end_object(&w);
  expect_str("the writer escapes strings and separates items", kaps_buf_cstr(&out),
             "{\"text\":\"line\\none \\\"quoted\\\" \\\\ \\u0001 caf\xc3\xa9\",\"list\":[3,2.5,true,null],\"empty\":{}}");
  v = kaps_json_parse(out.data, out.len, err, sizeof err);
  expect_str("what the writer writes, the parser reads back unchanged", kaps_json_string(kaps_json_get(v, "text")),
             "line\none \"quoted\" \\ \x01 caf\xc3\xa9");
  kaps_json_free(v);
  kaps_buf_free(&out);
  return check_done();
}
