# slice.h

Safer, more convenient C strings. A `Slice` is a pointer and a length, so finding, splitting and trimming need no null terminators and no copying. Nothing allocates memory.

Linux and gcc only for now. Each function is documented in [`include/slice.h`](include/slice.h).

## Examples

Runnable versions are in [`examples/`](examples). Build them with `./build.sh examples`.

### Search

```c
const struct Slice path = slice_construct0("/home/user/Notes.TXT");

if (slice_starts_with_cstr(path, "/home/")) {
    printf("in a home directory\n");
}

const struct OptionSlice found = slice_find_ignore_case_cstr(path, "notes");
if (found.some) {
    printf("found %.*s\n", (int)found.value.length, found.value.data);
}
```

```text
in a home directory
found Notes
```

### Split, trim and convert

```c
struct SliceSplit parts = slice_splitn_cstr(slice_construct0("port = 8080"), "=", 2);
const struct Slice key = slice_trim(slice_split_next(&parts).value);
const struct Slice value = slice_trim(slice_split_next(&parts).value);

const struct OptionU16 port = slice_to_u16(value);
if (port.some) {
    printf("%.*s is %u\n", (int)key.length, key.data, port.value);
}
```

```text
port is 8080
```

### Replace and remove

```c
/* Into a new buffer: the input is left alone. */
char output[32];
const struct OptionSlice replaced = slice_replace_cstr(slice_construct0("one two two"), "two", "three", output, sizeof(output));
if (replaced.some) {
    printf("%.*s\n", (int)replaced.value.length, replaced.value.data);
}

/* In place: the text must fit in the buffer's capacity. */
char buffer[32] = "a-b-c";
struct SliceMut text = slice_mut_construct(buffer, 5, sizeof(buffer));
slice_remove_mut_cstr(&text, "-");
printf("%.*s\n", (int)text.length, text.data);
```

```text
one three three
abc
```

## Build options

```sh
./build.sh           # bin/slice: test binary (default)
./build.sh static    # bin/libslice.a
./build.sh shared    # bin/libslice.so
./build.sh header    # bin/slice.h: single-file version
./build.sh examples  # bin/example_*: one binary per file in examples/
./build.sh all
./clean.sh           # delete everything in bin/
```

- **Header-only:** `bin/slice.h` is generated from `include/slice.h` and `src/slice.c`, so your source layout stays the same. In exactly one `.c` file, add `#define SLICE_IMPLEMENTATION` before including it.
- **Flags:** libraries use the same default flags as the tests, so they're unoptimized with asserts on. For a release build, run `CFLAGS="-O2 -DNDEBUG -Wall -Wextra" ./build.sh static`.

The test suite passes against the static library, the shared library, and the generated header across two `.c` files. The shared library exports only the public API.
