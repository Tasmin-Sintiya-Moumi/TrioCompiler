#include <iostream>
using namespace std;

int main() {
    int a = 7;
    int b = 3;
    if (a > b && b > 0) {
        cout << a << endl;
    } else if (a == b) {
        cout << b << endl;
    } else {
        cout << 0 << endl;
    }
    if (!(a < b)) {
        cout << 1 << endl;
    }
    return 0;
}
