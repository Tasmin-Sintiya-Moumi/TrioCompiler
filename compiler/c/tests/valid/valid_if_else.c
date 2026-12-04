#include <stdio.h>

int main(void) {
    int a = 7;
    int b = 3;
    if (a > b && b > 0) {
        printf("%d\n", a);
    } else if (a == b) {
        printf("%d\n", b);
    } else {
        printf("%d\n", 0);
    }
    if (!(a < b)) {
        printf("%d\n", 1);
    }
    return 0;
}
