import java.util.Scanner;
public class Main {
    public static void main(String[] args) {
        Scanner sc = new Scanner(System.in);
        System.out.print("Enter values: ");
        int a = sc.nextInt();
        double b = sc.nextDouble();
        System.out.println("Done");
        System.out.println(a);
        System.out.println(b);
        if (a > 0) {
            System.out.println("Positive");
        } else {
            System.out.println("Not positive");
        }
        while (a > 0) {
            a = a - 1;
        }
        sc.close();
    }
}
