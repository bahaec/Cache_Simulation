#ifndef CACHE_HPP
#define CACHE_HPP

#include <systemc>
#include <unordered_map>
#include <vector>
#include <string>
#include <cmath>
#include <fstream>

using namespace sc_core;
using namespace std;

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

// output stream to show simulation details
ofstream outfile;

extern "C" struct Result run_simulation(int cycles, int direct_mapped, unsigned cachelines, unsigned cacheline_size,  unsigned cache_latency, unsigned memory_latency, int num_requests, struct Request actual_requests[], char* trace_file_name, int strategy);

SC_MODULE(CACHE) {
    //clock
    sc_in<bool> clk;

    //cache attributes
    int cycles;
    int direct_mapped;
    unsigned cacheline_size;
    unsigned cachelines;
    unsigned cache_latency;
    unsigned memory_latency;
    unsigned miss_penalty;
    char* trace_file_name;
    unsigned to_wait = 0; //counts the number of cycles each request takes

    int offset_bits; //number of offset bits
    int offset_mask; //mask to extract offset from address
    int index_bits; //number of index bits
    int index_mask; //mask to extract index from address

    //request attributes
    int num_requests;
    vector<Request> requests;
    int cur_req = 0; //current request

    //result attributes
    size_t hits = 0;
    size_t misses = 0;
    size_t cycles_res = 0;
    size_t num_gates = 0;

    //abstraction of the cache as a vector of byte signals, tags as a vector of unsigned signals
    sc_vector<sc_signal<bool>> valid; // true if line is used
    sc_vector<sc_signal<unsigned>> tags; 
    sc_vector<sc_signal<char>> cache;

    //attributes for the replacement strategy
    int strategy;
    sc_signal<unsigned> lru_count; 
    sc_vector<sc_signal<unsigned>> replacement; 
    //LRU: for each cacheLine we save the last time it was used and increment the lru_count
    //LFU: for each cacheLine we save the frequency of use
    //FIFO: for each cacheSet we save the first line written

    //main memory: mapping every address to its value
    unordered_map<unsigned, char> ram;

    //tracefile
    sc_trace_file* trace_file;

    SC_CTOR(CACHE) ;
    CACHE(sc_module_name name, int cycles, int direct_mapped, unsigned cacheline_size, unsigned cachelines, unsigned cache_latency, unsigned memory_latency, char* trace_file_name, vector<Request> request_vector, int num_requests, int strategy) :
        sc_module(name), cycles(cycles),  direct_mapped(direct_mapped),  cacheline_size(cacheline_size),  
        cachelines(cachelines), cache_latency(cache_latency), memory_latency(memory_latency), 
        trace_file_name(trace_file_name), requests(request_vector), num_requests(num_requests), strategy(strategy) {

            //counting 4 gates for each bit
            //number of gates =   cache memory gates          +     tags gates        + valid bits gates + replacement strategy gates 
        if (direct_mapped) {
            num_gates = (8 * 4 * cachelines * cacheline_size) + (32 * 4 * cachelines) + (4 * cachelines) + (32 * 4); //counting lru_count because the signal is always present
        }
        else if (strategy == 2) {
            num_gates = (8 * 4 * cachelines * cacheline_size) + (32 * 4 * cachelines) + (4 * cachelines) + (32 * 4 + 32 * cachelines);
            //for FIFO we save a value in replacement for each set, so we devide cachelines by 4
        } 
        else {
            num_gates = (8 * 4 * cachelines * cacheline_size) + (32 * 4 * cachelines) + (4 * cachelines) + (32 * 4 + 32 * 4 * cachelines);
        }

        miss_penalty = memory_latency - cache_latency;

        //setting number of offset and index bits and masks
        offset_bits = log2(cacheline_size);
        if (direct_mapped) {
            index_bits = static_cast<int>(ceil(log2(cachelines)));
        } 
        else {
            index_bits = static_cast<int>(ceil(log2(cachelines / 4)));
        }
        offset_mask = (1 << offset_bits) - 1;
        index_mask = ((1 << index_bits) - 1) << offset_bits;

        try {
            //initialize vector sizes for replacement strategies
            if(direct_mapped == 0) {
                if (strategy == 2) {
                    replacement.init(cachelines / 4); //FIFO: one attribute for each cacheSet
                } 
                else {
                    replacement.init(cachelines);//LRU/LFU: one attribute for each cacheLine
                }
            }

            //initialize cache and tags and valid
            cache.init(cacheline_size * cachelines);
            tags.init(cachelines);
            valid.init(cachelines);

            //initialize cache bytes with zeros
            for (int i = 0; i < cacheline_size * cachelines; i++) {
                cache[i].write(0);
            }

            //initialize tags and valid 
            for (int i = 0; i < cachelines; i++) {
                tags[i].write(-1);
                valid[i].write(false);

            }

            //initalize tracefile if required 
            if (trace_file_name) {
                trace_file = sc_create_vcd_trace_file(trace_file_name);
                setup_tracing();
            }
        }
        catch(...) {
            cerr << "Not enough memory :\nCache is too big please choose smaller values for cahelines and cacheline-size" <<"\n";
            cycles = 0;
        }

        SC_THREAD(execute_request);
        sensitive << clk.neg(); //using falling edge to setup tracefile correctly
    }


    void setup_tracing() {
        //trace lru_count attribute
        if (direct_mapped == 0 && strategy == 0) {
            lru_count.write(0);
            sc_trace(trace_file, lru_count, "LRU count");
        }

        string name_prefix; //prefix for the name of replacement attributes in the tracefile
        switch (strategy) {
            case 0: name_prefix = "Last time of use of line : "; break;
            case 1: name_prefix = "Frquency of use of line : "; break;
            default: name_prefix = "First in of cacheset : "; break;
        }

        for (int i = 0; i < cachelines; i++) { 
            //trace tag
            string tag_name = "Tag of line : " + to_string(i);
            sc_trace(trace_file, tags[i], tag_name);
            //trace valid
            string valid_name = "Valid of line : " + to_string(i);
            sc_trace(trace_file, valid[i], valid_name);

            //trace replacement strategy attributes
            if (direct_mapped == 0) {
                if (strategy == 2 && i % 4 == 0) {
                    replacement[i/4].write(0);
                    string name = name_prefix + to_string(i/4);
                    sc_trace(trace_file, replacement[i/4], name);
                } 
                else if (strategy != 2) {
                    replacement[i].write(0);
                    string name = name_prefix + to_string(i);
                    sc_trace(trace_file, replacement[i], name);
                }
            }

            //trace each byte of the line
            for (int j = 0; j < cacheline_size; j++) {
                string byteName = "Line: " + to_string(i) + "; Byte: " + to_string(j);
                sc_trace(trace_file, cache[i * cacheline_size + j], byteName);
            }
        }
    }


    void execute_request() {
        outfile.open("simulaton_details.txt");
        outfile << "Executed Requests" << "\n";

        if(cycles == 0) {
            if(trace_file_name) sc_close_vcd_trace_file(trace_file);
            outfile.close();
            return;
        }

        wait(); //waiting the first cycle to set up trace values correctly         
        cycles_res++;
        
        while(cur_req < num_requests && cycles_res + cache_latency < cycles) { //requests not done and enough cycles left
            
            cycles_res++;

            if(to_wait) { //waiting for cycles left from the last request
                to_wait--;
                wait();
                continue;
            }

            //current request
            outfile << "\n" << "req " << cur_req << " : " << "\n";
            Request current_request = requests[cur_req];
            
            //extracting tag, index, and offset
            int offset = current_request.addr & offset_mask;
            int index = (current_request.addr & index_mask) >> offset_bits;
            int tag = current_request.addr >> (offset_bits + index_bits);
            
            if (current_request.we) { //write request
                to_wait += memory_latency;
                if(cycles_res + to_wait > cycles) { //not enough cycles left to execute request
                    break;
                }

                outfile << "writing " <<  current_request.data << " to address " << current_request.addr << "\n";
                vector<char> data = convert_uint_to_vector(current_request.data);
                write_mem(current_request.addr, data);

                //writing in cache (only if the address fits correctly in cache)
                if (direct_mapped && index < cachelines) {
                    set_cache_direct(current_request.addr, tag, index, offset);
                }
                else if (index * 4 < cachelines) {
                    set_cache_fourway(current_request.addr, tag, index, offset);
                }
            } 
            else { //read request
                to_wait += cache_latency;
                if (direct_mapped) {
                    get_cache_direct(current_request.addr, tag, index, offset);
                }
                else {
                    get_cache_fourway(current_request.addr, tag, index, offset);
                }
                // in case of cache miss the to_wait variable is already incremented by miss_penalty

                if(cycles_res + to_wait > cycles) { //not enough cycles left to execute request
                    break;
                }
            }
            cur_req++;
            wait();
        }



        if(cur_req < num_requests) { //did not excecute all requests
            cycles_res = SIZE_MAX;
        } 
        else {
            cycles_res += to_wait;
        }

        if(trace_file_name) sc_close_vcd_trace_file(trace_file);
        outfile.close();
    }

    
    void write_mem(unsigned address, vector<char> data) { //writes 4 bytes of memory
        for (int i = 0; i < 4; i++) {
            ram[address + i] = data[i];
        }
    }

    vector<char> read_mem(unsigned address) { //reads 4 bytes of memory
        vector<char> v;
        char b;
        for (int i = address; i < address + 4; i++) {
            if (ram.find(i) != ram.end()) {
                b = ram[i];
            } 
            else {
                b = 0;
            }
            v.push_back(b);
        }
        return v;
    }
    
    char read_mem_byte(unsigned address) { //reads one byte of memory
        if (ram.find(address) != ram.end()) {
            return ram[address];
        } 
        return 0;
    }


    void get_cache_direct(unsigned address, unsigned tag, unsigned index, unsigned offset) {
        vector<char> data;
        unsigned data_int;

        int start_byte = index * cacheline_size + offset; //byte at which we start reading data

        bool tag_match = false; //check if all four bytes are in lines that match the needed tag
        if (index < cachelines && start_byte + 3 < cacheline_size * cachelines) { //all four bytes are inside the cache
            tag_match = true;
            for (int i = start_byte; i <= start_byte + 3; i++) {
                tag_match = tags[i/cacheline_size] == tag && valid[i/cacheline_size].read();
                if(!tag_match) break;
            }
        }
        
        if (tag_match) { //hit
            hits++;
            outfile << "hit" << "\n"; 
            
            for (int i = 0; i < 4; i++) { //extracting 4 bytes of memory
                data.push_back(cache[i+start_byte].read()) ;
            }
            data_int = convert_vector_to_uint(data);
            outfile << "reading from line " << index << " data: " << data_int << "\n";
        } 
        else { // miss
            to_wait += miss_penalty;
            if(cycles_res + to_wait > cycles) { //not enough cycles left to execute request (handeled in execute_request)
                return;
            }

            misses++;
            outfile << "miss" << "\n";

            data = read_mem(address);
            data_int = convert_vector_to_uint(data);
            outfile << "reading from memory data: " << data_int << "\n";
            
            if (index < cachelines) { //address fits correctly in cache
                set_cache_direct(address, tag, index, offset);
            }
        }

        requests[cur_req].data = data_int;
    }

    void set_cache_direct(unsigned address, unsigned tag, unsigned index, unsigned offset) {
        unsigned start_address = address - offset; //address corresponding to the first byte to be written
        unsigned end_address; //address corresponding to the last byte to be written (excluded)
        
        tags[index].write(tag);
        valid[index].write(true);

        int nb_lines_add = 0; //nb of cache lines to be written other than the startline (in case of insuffiscient line)
        if(offset + 3 >= cacheline_size && cacheline_size) {
            nb_lines_add = (offset + 3 - cacheline_size + 1) / cacheline_size ;
            if((offset + 3 - cacheline_size + 1) % cacheline_size) nb_lines_add++;
        }

        if (offset + 3 >= cacheline_size && index + nb_lines_add < cachelines ) { //line insufficient but cache sufficient
            end_address = start_address + ((nb_lines_add + 1) * cacheline_size); 

            for(int i = 1 ; i <= nb_lines_add ; i++) {
                tags[index + i].write(tag);
                valid[index + i].write(true);
            }
        }
        else if(offset + 3 < cacheline_size) { //data fits in the line
            end_address = start_address + cacheline_size;
        }
        else { // cache insufficient -> write until the end 
           end_address = start_address + cacheline_size * (cachelines - index); // end of the cache
            for(int i = 1 ; i < cachelines - index ; i++) {
                tags[index + i].write(tag);
                valid[index + i].write(true);
            }
        }

        unsigned cache_index = index * cacheline_size;

        for (unsigned i = start_address; i < end_address; i++) {
            cache[cache_index++] = read_mem_byte(i);
        }
        outfile << "writing data in cacheline: " << index << "\n";
    }
void get_cache_fourway(unsigned address, unsigned tag, unsigned index, unsigned offset) {
        vector<char> data;
        unsigned data_int;

        int i = 6; //variable used to check for a cache miss

        if (index * 4 < cachelines) { //address fits correctly in cache
            i=0;
            for (; i < 4; i++) {
                int start_line = index*4+i;

                if (tags[start_line].read() == tag && valid[start_line].read()) { //found a line that fits the tag
                    
                    int start_byte = start_line * cacheline_size + offset; //byte at which we start reading data

                    bool tag_match = false; //check if all four bytes are in lines that match the needed tag
                    if (start_byte + 3 < cacheline_size * cachelines) { //all four bytes are inside the cache
                        tag_match = true;
                        for (int j = start_byte; j <= start_byte + 3; j++) {
                            tag_match = tags[j/cacheline_size] == tag && valid[j/cacheline_size].read();
                            if(!tag_match) break;
                        }
                    }

                    if (!tag_match) {
                        i = 5;
                        break;
                    }
                    
                    //hit
                    hits++; 
                    outfile << "hit" << "\n";
                   
                    //update replacement strategy attributes
                    if (strategy == 0) {// LRU
                        replacement[start_line].write(lru_count.read());
                        lru_count.write(lru_count.read() + 1);
                    } else if (strategy == 1) { // LFU
                        replacement[start_line].write(replacement[start_line].read() + 1);
                    }
                    
                    for (int j = 0; j < 4; j++) {
                        data.push_back(cache[start_byte + j].read());
                    }
                    
                    data_int = convert_vector_to_uint(data);
                    outfile << "reading from line " << start_line << " data: " << data_int << "\n";
                    break;
                }
            }
        }

        if(i >= 4) { //miss
            // i == 4 -> for loop ended witout finding a corresponding tag
            // i == 5 -> not all four bytes matched the needed tag
            // i == 6 -> address doesn't fit in cache 
            to_wait += miss_penalty;
            if(cycles_res + to_wait > cycles) { //not enough cycles left to execute request
                return;
            }

            misses++;
            outfile << "miss" << "\n";

            data = read_mem(address);
            data_int = convert_vector_to_uint(data);
            outfile << "reading from memory data: " << data_int << "\n";

            if (i < 6) { //address fits correctly in cache
                set_cache_fourway(address, tag, index, offset);
            }
        }
        requests[cur_req].data = data_int;
    }

    void set_cache_fourway(unsigned address, unsigned tag, unsigned index, unsigned offset) {
        int start_line;

        bool set_full = true; //check if the needed set is full
        for (int i = 0; i < 4; i++) {
            if (!valid[index*4+i].read() || (tags[index*4+i].read() == tag && valid[index*4+i].read())) { 
                //cachelineline is free or found same tag
                set_full = false;
                start_line = index*4+i;
                break;
            }
        }
        if (set_full) { //choosing a line to replace base on replacement strategy
            if (strategy == 0) { //LRU
                unsigned lru_i = UINT32_MAX;
                for (int i = index*4; i < index*4 + 4; i++) {
                    if (replacement[i].read() < lru_i) {
                        start_line = i;
                        lru_i = replacement[i].read();
                    }
                }
            } 
            else if (strategy == 1) { //LFU
                unsigned lfu_i = UINT32_MAX;
                for (int i = index*4; i < index*4 + 4; i++) {
                    if (replacement[i].read() < lfu_i) {
                        start_line = i;
                        lfu_i = replacement[i].read();
                    }
                }  
            }
            else { //FIFO
                start_line = index * 4 + replacement[index].read(); 
            } 
        }

        
        update_replacement_strategy(start_line);

        unsigned start_address = address - offset; //address corresponding to the first byte to be written
        unsigned end_address; //address corresponding to the last byte to be written (excluded)

        tags[start_line].write(tag);
        valid[start_line].write(true);

        int nb_lines_add = 0; //nb of cache lines to be written other than the startline (in case of insuffiscient line)
        if(offset + 3 >= cacheline_size && cacheline_size) {
            nb_lines_add = (offset + 3 - cacheline_size + 1) / cacheline_size ;
            if((offset + 3 - cacheline_size + 1) % cacheline_size) nb_lines_add++;
        }

        if (offset + 3 >= cacheline_size && start_line + nb_lines_add < cachelines) { //line insufficient but cache sufficient
            end_address = start_address + ((nb_lines_add + 1) * cacheline_size);
            for(int i = 1 ; i <= nb_lines_add ; i++) {
                tags[start_line + i].write(tag);
                valid[start_line + i].write(true);
                update_replacement_strategy(start_line + i);
            }
        }
        else if(offset + 3 < cacheline_size) { //data fits in the line
            end_address = start_address + cacheline_size;
        }
        else { // cache insufficiant -> write until the end 
            end_address = start_address + cacheline_size * (cachelines - start_line); // end of the cache
            for(int i = 1 ; i <= cachelines - start_line - 1 ; i++) {
                tags[start_line + i].write(tag);
                valid[start_line + i].write(true);
                update_replacement_strategy(start_line + i);
            }
        }

        int cache_index = start_line * cacheline_size;

        for (unsigned i = start_address; i < end_address; i++) {
            cache[cache_index++] = read_mem_byte(i);
        }
        outfile << "writing data in cacheline: " << start_line << "\n";
        
    }

    void update_replacement_strategy(unsigned line) {
        //update replacement strategies in case of multiple cachelines written
        if (strategy == 0) {// LRU
            replacement[line].write(lru_count.read()); 
            lru_count.write(lru_count.read() + 1);
        } 
        else if (strategy == 1) { // LFU
            replacement[line].write(1); //reset frequency to 1 
        }
        else { // FIFO
            replacement[line/4].write((replacement[line/4].read() + 1) % 4); //lines got in simultaneously
        }
    }


    vector<char> convert_uint_to_vector(unsigned data) {
        vector<char> v;
        v.push_back((data & 0xFF000000) >> 24);
        v.push_back((data & 0xFF0000) >> 16);
        v.push_back((data & 0xFF00) >> 8);
        v.push_back(data & 0xFF);
        return v;
    }

    unsigned convert_vector_to_uint(vector<char> v) {
        unsigned d = 0;
        d |= static_cast<unsigned char>(v[0]) << 24;
        d |= static_cast<unsigned char>(v[1]) << 16;
        d |= static_cast<unsigned char>(v[2]) << 8;
        d |= static_cast<unsigned char>(v[3]);
        return d;
    }

};
#endif