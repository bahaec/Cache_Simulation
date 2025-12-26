#include "cache.hpp"

struct Result run_simulation(int cycles, int direct_mapped, unsigned cachelines, unsigned cacheline_size,  unsigned cache_latency, unsigned memory_latency, int num_requests, struct Request actual_requests[], char* trace_file_name, int strategy) {
    
    sc_clock clk("clk", 1, SC_NS);
    vector<Request> request_vector(actual_requests, actual_requests + num_requests);
    
    CACHE cache("cache", cycles, direct_mapped, cacheline_size, cachelines, cache_latency, memory_latency, trace_file_name, request_vector, num_requests, strategy);
    cache.clk(clk);

    sc_start(cycles, SC_NS);

    Result res = {
        .cycles = cache.cycles_res,
        .misses = cache.misses,
        .hits = cache.hits,
        .primitiveGateCount = cache.num_gates
    };
    
    //in case cycles == 0
    if(cycles == 0 && num_requests > 0) res.cycles = SIZE_MAX;


    //Outputing the result of the simulation
    cout << "\n" << "Result :" << "\n";
    cout << "cycles: " << res.cycles << " | misses: " << res.misses << " | hits: " << res.hits << " | gates: " << res.primitiveGateCount << "\n";

    return res;
}

//default
int sc_main(int argc, char* argv[]) {
    cout << "ERROR" << endl;
    return 1;
}