int main() {
    int x;
    int y = 5;
    int unused_var;

    if (1) {
        printf("Hello");
    }

    if (x = 10) {
        printf("Suspicious");
    }

    y = x + 2; 

    return 0;
    y = 10; 
}