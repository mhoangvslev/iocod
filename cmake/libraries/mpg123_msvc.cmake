# Run in mpg123's source directory. Its project enables the generic ASM
# language, which MSVC has no rules for: Ninja then fails to generate, and
# Visual Studio hands it our .asm files. MSVC builds need none of it.
set(LISTS ports/cmake/CMakeLists.txt)
file(READ ${LISTS} text)
string(REPLACE "LANGUAGES C ASM)" "LANGUAGES C)" text "${text}")
file(WRITE ${LISTS} "${text}")
