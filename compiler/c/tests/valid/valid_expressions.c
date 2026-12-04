#include <stdio.h>

int main(void) {
    int x = 2 + 3 * 4;
    int y = (x - 4) / 2;
    int z = x % 5;
    float f = 1.5 * 2;
    int w = 0 + x * 1;
    printf("%d\n", x);
    printf("%d\n", y);
    printf("%d\n", z);
    printf("%d\n", f);
    printf("%d\n", w);
    return 0;
}
