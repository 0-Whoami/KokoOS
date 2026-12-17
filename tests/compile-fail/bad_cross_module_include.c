/* Compiling kernel TU without -Ios/include must fail when including OS headers. */
#include <os/app.h>

int bad_boundary;
