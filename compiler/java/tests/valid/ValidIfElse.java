public class ValidIfElse {
    public static void main(String[] args) {
        int a = 7;
        int b = 3;
        if (a > b && b > 0) {
            System.out.println(a);
        } else if (a == b) {
            System.out.println(b);
        } else {
            System.out.println(0);
        }
        if (!(a < b)) {
            System.out.println(1);
        }
    }
}
