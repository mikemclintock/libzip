/*
  Copyright (C) 2026 Dieter Baron and Thomas Klausner

  This file is part of libzip, a library to manipulate ZIP archives.
  The authors can be contacted at <info@libzip.org>

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions
  are met:
  1. Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
  2. Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.
  3. The names of the authors may not be used to endorse or promote
     products derived from this software without specific prior
     written permission.

  THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS
  OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
  WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY
  DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
  GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
  IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
  OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmocka_utilities.h"
#include "zip.h"

/* Out-of-range compression flags must not wrap modulo 2^16 into a valid
   level (65537 -> 1) or into the internal TorrentZip sentinel value
   (131071 and ZIP_UINT32_MAX -> 65535).  The deflate implementation
   treats any value outside 1..9 (other than the sentinel) as the
   default level, so such flags must produce the same compressed size
   as flags 0. */

static char data[262144];

static zip_uint64_t compressed_size(zip_uint32_t flags) {
    char path[64];
    int error = 0;
    zip_t *za;
    zip_source_t *source;
    zip_int64_t index;
    zip_stat_t stat;

    snprintf(path, sizeof(path), "compression_flags_%u.zip", flags);
    remove(path);

    za = zip_open(path, ZIP_CREATE | ZIP_TRUNCATE, &error);
    assert_non_null(za);

    source = zip_source_buffer(za, data, sizeof(data), 0);
    assert_non_null(source);

    index = zip_file_add(za, "file", source, ZIP_FL_OVERWRITE);
    assert_int_not_equal(index, -1);

    assert_int_equal(zip_set_file_compression(za, (zip_uint64_t)index, ZIP_CM_DEFLATE, flags), 0);
    assert_int_equal(zip_close(za), 0);

    za = zip_open(path, ZIP_RDONLY, &error);
    assert_non_null(za);
    zip_stat_init(&stat);
    assert_int_equal(zip_stat_index(za, 0, 0, &stat), 0);
    assert_int_equal(zip_close(za), 0);
    remove(path);

    return stat.comp_size;
}

static void test_compression_flags_no_truncation(void **state) {
    zip_uint64_t default_size;
    zip_uint64_t level_1_size;

    (void)state;

    default_size = compressed_size(0);
    level_1_size = compressed_size(1);

    /* The test data must actually distinguish level 1 from the default,
       otherwise the aliasing checks below would be vacuous. */
    assert_int_not_equal(level_1_size, default_size);

    assert_int_equal(compressed_size(65537), default_size);
    assert_int_equal(compressed_size(131071), default_size);
    assert_int_equal(compressed_size(ZIP_UINT32_MAX), default_size);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_compression_flags_no_truncation),
    };
    unsigned int x = 12345;
    size_t i;

    for (i = 0; i < sizeof(data); i++) {
        x = x * 1103515245 + 12345;
        data[i] = "abcdefghij "[(x >> 16) % 11];
    }

    return cmocka_run_group_tests(tests, NULL, NULL);
}
