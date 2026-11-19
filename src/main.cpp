#include <simulation/simulation.h>
#include <iostream>
int main(int argc,char **argv) {
    if(argc!=3) { std::cerr<<"Usage: warriors SCENARIO.json OUTPUT_DIRECTORY\n"; return 2; }
    try { Simulation simulation(loadScenario(argv[1]),argv[2]); simulation.run();
        std::cout<<"Simulation finished at "<<simulation.time()<<" s. Results: "<<argv[2]<<'\n';
    } catch(const std::exception &e) { std::cerr<<"warriors: "<<e.what()<<'\n'; return 1; }
}
