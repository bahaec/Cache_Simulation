#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#define SIZE 50

int A[SIZE][SIZE]; int B[SIZE][SIZE]; int C[SIZE][SIZE];

void matrix_multiplication() {
    FILE *file = fopen("../examples/matrix_mul.csv", "w");
    if (!file) {
        printf("Failed to open file\n");
        return;
    }
    int i = 0,j = 0,k = 0;
    fprintf(file, "W,%u,0\n",&i);
    fprintf(file, "W,%u,0\n",&j);
    fprintf(file, "W,%u,0\n",&k);

    fprintf(file, "R,%u\n",&i);
    
    
    for (; i < SIZE; i++) {

        fprintf(file, "R,%u\n",&j);

        j = 0;
        for (; j < SIZE; j++) {

            fprintf(file, "R,%u\n",&k);
            k = 0;
            for (;k < SIZE; k++) {
                fprintf(file, "R,%u\n", (void*)&A[i][k]);
                fprintf(file, "R,%u\n", (void*)&B[k][j]);
                fprintf(file, "R,%u\n", (void*)&C[i][j]);

                C[i][j] += A[i][k] * B[k][j];
                fprintf(file, "W,%u,%u\n", (void*)&C[i][j], C[i][j]);

                fprintf(file, "W,%u,%u\n",&k,k+1);
                fprintf(file, "R,%u\n",&k);

            }
            

            fprintf(file, "W,%u,%u\n",&j,j+1);
            fprintf(file, "R,%u\n",&j);
        }


        fprintf(file, "W,%u,%u\n",&i,i+1);
        fprintf(file, "R,%u\n",&i);
    }
    fclose(file);
}


int main(){
    for(int i = 0 ; i < SIZE ; i++){
        for(int j = 0 ; j < SIZE ; j++){
            A[i][j] = rand();
            B[i][j] = rand();
            C[i][j] = rand();
        }
    }
    
    matrix_multiplication();

}