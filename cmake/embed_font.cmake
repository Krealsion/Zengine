# Write a file's bytes out as a C++ array.
file(READ "${FROM}" bytes HEX)
string(LENGTH "${bytes}" digits)
math(EXPR size "${digits} / 2")
string(REGEX REPLACE "(................................)" "\\1\n" bytes "${bytes}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
file(WRITE "${TO}"
  "extern const unsigned char zen_basic_font[];\n"
  "extern const unsigned long long zen_basic_font_size;\n"
  "const unsigned char zen_basic_font[] = {\n${bytes}};\n"
  "const unsigned long long zen_basic_font_size = ${size};\n")
