#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#include <limits.h>

typedef struct Request {
    __uint32_t addr;
    __uint32_t data ;
    int we;
}Request;
typedef struct Result {
    size_t cycles ;
    size_t misses ;
    size_t hits ;
    size_t primitiveGateCount ;
}Result;

struct Request* requests ; //array of requests (size will be determined by number of lines in csv file)
struct Request* actual_requests; //same as above but with a correct size (after ignoring empty lines in csv file)
char* line; //string to store each line from csv file during input parsing

extern struct Result run_simulation(int cycles, int direct_mapped, unsigned cachelines, unsigned cacheline_size,  unsigned cache_latency, unsigned memory_latency, int num_requests, struct Request actual_requests[], char* trace_file_name, int strategy);

void print_usage() { //in case of an incorrect option or by typing -h/--help
    printf("Usage: temp [options] <Filename>\n");
    printf("Options: \n");
    printf("-c <Number> / --cycles <Number> => The number of cycles that will be simulated.\n");
    printf("--directmapped =>  Simulates a directmapped cache.\n");
    printf("--fourway =>  simulates a fourway associative cache.\n");
    printf("-s <Number> / --strategy <Number> => Replacement strategy (0: LRU, 1: LFU, 2: FIFO)\n");
    printf("--cacheline-size <Number> => The size of a chacheline in Byte.\n");
    printf("--cachelines <Number> => The number of cachelines.\n");
    printf("--cache-latency <Number> =>  The cache latency in cycles.\n");
    printf("--memory-latency <Number> => The memory latency in cycles.\n");
    printf("--tf=<Dateiname> => Output file for a trace file with all signals.\n");
    printf("-h/--help => Description of all options of the programm +  Usage examples + Programm finishes.\n");
    printf("<Filename> => Positional Argument : The input file (must have csv format).\n");
    printf("For long options you can just write a prefix (longer than one character) of the option's name after the two dashes.\n");
    printf("\nAn example would be:\n");
    printf("./cache_sim -c 9999999 --fourway -s 0 --cacheline-size 64 --cachelines 256 --cache-latency 1 --memory-latency 100 ");
    printf("examples/eg.csv\n");

}

void print_example_input() { //in case of a probelm in the csv file
    printf("\nThe CSV input file should follow in each line the format: \n");
    printf("W|R, address, data\nwhere address and data are 32 bit (for address unsigned) integers in decimal or hexadecimal base ");
    printf("and lines beginning with 'R' should end after the address (without giving data)\n");
    printf("An example would be:\nW, 0xabc, 1337\nW, 0, 1\nR,1\nR, 0x0\nW, 0, 0x1337\n");
}

//global variables to close / free in case of an error or after successful simulation

char* trace_file_name = NULL;
char* input_file_name = NULL;
FILE* csv_file = NULL;

void clean_all() { //freeing / closing everything 
    if(trace_file_name != NULL)  free(trace_file_name);
    if(input_file_name != NULL) free(input_file_name);
    if(csv_file != NULL) fclose(csv_file);
    if(requests != NULL) free(requests);
    if(actual_requests != NULL) free(actual_requests);
    if(line != NULL) free(line);
}


bool is_octal(char* src) { //chacks if an integer (as a string) is in octal base 
    int len = strlen(src);
    char* temp = src;
    while(len-- && *temp == ' ') temp++;
    if(*temp == '+') temp++;
    if(*temp == '0' && *(temp+1) != '\0' && *(temp+1) != 'x' && *(temp+1) != 'X') return true;
    return false;
}

int conv_from_str_to_int(char *src, int base) {
    errno = 0; //Reset errno for error handling: errno is global var in C/C++ to indicate error if a library func here strtol() encounters an error
    char *endptr; //Pointer to detect invalid characters
    long long value = strtol(src, &endptr, base); //Conversion
    if (*endptr != '\0' || errno || value > INT_MAX || value < INT_MIN) { //Check for conversion errors
        fprintf(stderr, "Invalid number (either out of the 32 bit signed int range or with invalid characters): %s\n" , src); 
        clean_all();
        exit(1); 
    }
    if(base == 0 && is_octal(src)) { //dont allow octal base (only decimal or hexadecimal are allowed)
        fprintf(stderr, "Expected value to be in decimal or hexadecimal but not octal: %s\n",src);
        clean_all();
        exit(1);
    }
    return value;
}

bool is_negative(char* src) { //checks if an integer (as a string) is negative
    int len = strlen(src);
    char* temp = src;
    while(len-- && *temp == ' ' ) {
        temp++;
    }
    if(*temp == '-') return true;
    return false;
}

unsigned conv_from_str_to_uint(char* src, int base) { //same as conv_from_str_to_int but uses strtoul and doesnt allow negatives
    errno = 0; 
    char *endptr; 
    unsigned long long value = strtoul(src, &endptr, base); 
    if (*endptr != '\0' || errno || errno == ERANGE || value > UINT_MAX) { 
        fprintf(stderr, "Invalid number (either out of the 32 bit unsigned int range or with invalid characters): %s\n" , src); 
        clean_all();
        exit(1); 
    }
    if(is_negative(src)) {
        fprintf(stderr, "Expected this number to be non-negative : %s\n",src );
        clean_all();
        exit(1);
    }
    if(base == 0 && is_octal(src)) {
        fprintf(stderr, "Expected value to be in decimal or hexadecimal but not octal: %s\n",src);
        clean_all();
        exit(1);
    }
    return value;
}

size_t count_lines(FILE* file, int max_line_size) { //count lines of a file
    if (fgetc(file) == EOF) return 0;
    rewind(file);
    size_t lines = 0;
    char line[max_line_size]; 
    while(fgets(line, sizeof(line), file)) {
        lines++;
    }
    rewind(file);
    return lines;
}

int count_max_line_size(FILE* file) { //counts the maximum size of a line in some file
    int c;
    int max = 0;
    int m = 1;
    while ((c = fgetc(file)) != EOF) {
        m++;
        if (c == '\n') {
            if (m > max) {
                max = m;
            }
            m = 1;
        }
    }
    if (m > max) {
        max = m;
    }
    rewind(file); //go back to beginning of the file
    return max+1; //add one to account for null byte
}

char* rem_space(char *str) { //remove spaces from the beginning and end of a string
    if(str == NULL) return str;
    int i = 0;
    int len = strlen(str);

    while (i < len && (str[i] == ' ' || str[i] == '\t') ) {
        i++;
    }

    if (i < len) {
        str = str + i;
    }
    len = strlen(str);
    while(len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' ) ) len--;
    str[len] = '\0';

    return str;
}

char * pointer = NULL; //current position in a csv file line

char* get_next_csv(char* src , char stop) { //returns the next field in a line of a csv file
    if(src != NULL) pointer = src;
    char * res = pointer;
    while (*pointer != '\0' && *pointer != '\n' && *pointer != '\r' && *pointer != stop) {
        pointer++;
    }
    if(*pointer == '\0') return res;
    *pointer = '\0';
    pointer++;
    return res;
}

bool has_comma(char* str) { //chacks if a string contains the character ','
    int len = strlen(str);
    for(int i = 0 ; i < len ; i++) {
        if(str[i] == ',') return true;
    }
    return false;
}


//main

int main(int argc, char *argv[]) {

    if(argc < 2) {
        fprintf(stderr, "Error: You need to add arguments!\n");
        print_usage();
        return 1;
    }

    //default values for params (fourway or direct_mapped will be decided later)
    int cycles = 9999999; 
    int direct_mapped = 0;
    int four_way = 0; 
    int strategy = 0; //LRU 
    unsigned cacheline_size = 64; 
    unsigned cachelines = 256; 
    unsigned cache_latency = 1; 
    unsigned memory_latency = 100; 


    static struct option long_options[] = {
        {"cycles", 1 , 0, 'c'},
        {"directmapped", 0, 0, 0},
        {"fourway", 0, 0, 0},
        {"cacheline-size", 1, 0, 0},
        {"cachelines", 1, 0, 0},
        {"cache-latency", 1, 0, 0},
        {"memory-latency", 1, 0, 0},
        {"tf", 1, 0, 0},
        {"help", 0, 0, 'h'},
        {"strategy", 1 , 0, 's'},
        {0, 0, 0, 0} //to mark the end of array of struct option 
    };

    int long_opt_id = 0; 
    int c = 0; //opt_id if != NULL points to the index of the long option in long_options
    while((c = getopt_long(argc, argv, "hc:s:",long_options, &long_opt_id)) != -1) {
        switch(c) {
            case 0 :
                if(strcmp(long_options[long_opt_id].name, "directmapped") == 0)
                    direct_mapped = 1;

                else if(strcmp(long_options[long_opt_id].name, "fourway") == 0)
                    four_way = 1;

                else if(strcmp(long_options[long_opt_id].name, "cacheline-size") == 0)
                    cacheline_size = conv_from_str_to_uint(optarg,0);
                      
                else if(strcmp(long_options[long_opt_id].name, "cachelines") == 0)
                    cachelines = conv_from_str_to_uint(optarg,0);

                else if(strcmp(long_options[long_opt_id].name, "cache-latency") == 0)
                    cache_latency = conv_from_str_to_uint(optarg,0);

                else if(strcmp(long_options[long_opt_id].name, "memory-latency") == 0)
                    memory_latency = conv_from_str_to_uint(optarg,0);

                else if(strcmp(long_options[long_opt_id].name, "tf") == 0) {
                    trace_file_name = malloc(strlen(optarg) + 1);
                    strcpy(trace_file_name, optarg);
                }
                break;
            case 'c' :
                cycles = conv_from_str_to_int(optarg,0);
                break;
            case 's' :
                strategy = conv_from_str_to_int(optarg,0);
                break;
            case 'h':
                print_usage();
                clean_all();
                return 1;
            case '?' : //none of the above
                fprintf(stderr , "Invalid option found\n");
                print_usage();
                clean_all();
                return 1;
            default : 
                break;
        }   
    }

    //optind is the index of the next element to be processed in argv (initially it is 1)
    if(optind < argc) { //found the option for the input file name
        input_file_name = malloc(strlen(argv[optind]) + 1);
        strcpy(input_file_name, argv[optind]);
    } 
    else {
        fprintf(stderr, "Input file name is missing!\n");
        print_usage();
        clean_all();
        return 1;
    }
    //checking wrong scenarios
    if(memory_latency < cache_latency) {
        fprintf(stderr, "Memory latency cannot be smaller than the cache latency.\n");
        print_usage();
        clean_all();
        return 1;
    }
    if(direct_mapped && four_way) {
        fprintf(stderr, "Both cache Types cannot be selected at the same Time!\n");
        print_usage();
        clean_all();
        return 1;
    }
    if(cycles < 0) {
        fprintf(stderr, "Number of cycles to be simulated must be positive\n" );
        print_usage();
        clean_all();
        return 1;
    }
    if((cacheline_size & (cacheline_size - 1)) ) {
        fprintf(stderr, "The size of the cache line must be a power of two\n");
        print_usage();
        clean_all();
        return 1;
    }
    if(four_way && cachelines % 4) {
        fprintf(stderr, "Number of cache lines in a four-way set associative cache must be a multiple of 4\n");
        print_usage(); 
        clean_all();
        return 1;
    }
    if(strategy > 2 || strategy < 0) {
        fprintf(stderr, "The given strategy is not valid\n");
        print_usage();
        clean_all();
        return 1;
    }
    if(!direct_mapped && !four_way) { //setting default cache type
        if(cachelines % 4 == 0 && cachelines >= 4) four_way = 1;
        else direct_mapped = 1;
    }

    //outputing simulation parameters
    printf("\n------------------------\n");
    printf("cycles : %d\n", cycles);
    if (direct_mapped) {
        printf("direct mapped\n");
    }
    else {
        printf("4-way set associative\n");
        char* strat;
        switch (strategy) {
        case 0:
            strat = "LRU";
            break;
        case 1:
            strat = "LFU";
            break;
        case 2:
            strat = "FIFO";
            break;
        default:
            break;
        }
        printf("replacement strategy : %s\n", strat);
    }
    printf("cacheline_size : %u\n", cacheline_size);
    printf("cachelines : %u\n", cachelines);
    printf("cache_latency : %u\n", cache_latency);
    printf("memory_latency : %u\n", memory_latency);
    printf("traceFile : %s\n", trace_file_name);
    printf("inputFile : %s\n------------------------\n\n", input_file_name);

    ///* Getting Input: fetching csv file * ///

    size_t num_requests = 0;  

    csv_file = fopen(input_file_name, "r");

    
    
    if(csv_file == NULL) {
        fprintf(stderr , "Could not find file %s\n" , input_file_name);
        clean_all();
        exit(1);
    }

    int max_line_size = count_max_line_size(csv_file);
    
    size_t n_lines = count_lines(csv_file, max_line_size);

    requests = malloc(n_lines * sizeof(Request));
    if (requests == NULL) {
        fprintf(stderr, "Too much requests: memory insufficient.\n");
        clean_all();
        exit(1);
    }

    line = malloc(max_line_size);
    if (line == NULL) {
        fprintf(stderr, "Found a too long line in the input file: memory insufficient.\n");
        print_example_input();
        clean_all();
        exit(1);
    }
    //reading a line in each iteration (stored in the variable line) and filling the array requests
    while(fgets(line, max_line_size, csv_file)) {


        bool comma = has_comma(line); //to check later if the line is empty in case all fields are empty

        char* first = rem_space( get_next_csv(line , ',') );
        char* address = rem_space( get_next_csv(NULL, ',') );
        char* value = rem_space( get_next_csv(NULL, ',') );
        char* rest = rem_space( get_next_csv(NULL, '\n') ); //must be empty

        if(strlen(first) != 1 && comma) {
            fprintf(stderr, "Wrong access type: First field of an input line must be either R or W\n");
            print_example_input();
            clean_all();
            exit(1);
        }

        if(strlen(first) == 0 && strlen(address) == 0 && strlen(value) == 0 && strlen(rest) == 0) { //jump empty line
            continue;
        }
        
        if(strlen(rest)) {
            fprintf(stderr, "Found an input line with more than three fields.\n");
            print_example_input();
            clean_all();
            exit(1);
        }

        if(strlen(address) == 0) {
            fprintf(stderr, "Adress of some input line is missing\n");
            print_example_input();
            clean_all();
            exit(1);
        }

        
        unsigned addr = conv_from_str_to_uint(address,0);

        //checking for invalid addresses that cause an overflow
        if(UINT_MAX - addr < 3) {
            fprintf(stderr, "Invalid address: %u\nThe request tries to read/write after the ram limit.\n",addr);
            print_example_input();
            clean_all();
            exit(1);
        }
        
        requests[num_requests].addr = addr;

        char access_type = first[0];
        if(access_type == 'R') { //read request
            if(strlen(value)) {
                fprintf(stderr, "Found data in a read request\n");
                print_example_input();
                clean_all();
                exit(1);
            }

            requests[num_requests++].we = 0;
        }
        else if(access_type == 'W') { //write request
            if(strlen(value) == 0) {
                fprintf(stderr, "Value in one input line with a write request is missing\n");
                print_example_input();
                clean_all();
                exit(1);
            }

            requests[num_requests].data = conv_from_str_to_uint(value,0);
            requests[num_requests++].we = 1;
        }
        else{
            fprintf(stderr, "Wrong access type: First field of an input line must be either R or W\n");
            printf("%ld %s\n", num_requests,first);
            printf("%d;%u;%u\n", requests[0].we, requests[0].addr, requests[0].data);
            print_example_input();
            clean_all();
            exit(1);
        }
    }

    //num_requests = n_lines - #empty lines 
    actual_requests = malloc(num_requests * sizeof(Request)); //setting new array for requests with correct size
    if (actual_requests == NULL) {
        fprintf(stderr, "Too much requests: memory insufficient.\n");
        clean_all();
        exit(1);
    }

    for(int i = 0 ; i < num_requests ; i++) { //copying requests to the final array for requests
        actual_requests[i] = requests[i];
    }


    //simulation starts!
    struct Result res = run_simulation(cycles, direct_mapped, cachelines,  cacheline_size, cache_latency, memory_latency,num_requests, actual_requests, trace_file_name,strategy);

    clean_all();

    return 0;
}