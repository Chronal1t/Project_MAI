#include "tasks.h"
#include "algorithms_bridge.h"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <memory>
#include <random>
#include <stdexcept>

using namespace std;

using Clock = std::chrono::steady_clock;
template<class F> double measure(F function) {
    auto begin=Clock::now();function();return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
}
int main(int argc,char** argv) {
    bool smoke=argc>1&&string(argv[1])=="--smoke";
    const int sizes[]={100,500,1000,5000,10000,50000};
    cout<<"n,quick_ms,insertion_ms,merge_ms,linear_name_ms,binary_name_with_index_ms,top10_sort_ms,top10_bst_ms\n";
    cout<<fixed<<setprecision(6);
    for(int n:sizes) {
        if(smoke&&n>1000)break;
        std::mt19937 rng(2026);
        std::unique_ptr<Task[]> input(new Task[n]),work(new Task[n]),linear(new Task[n]),reference(new Task[n]);
        for(int i=0;i<n;++i)input[i]={i+1,1,nullopt,(i%13==0?"needle ":"Task ")+to_string(i),1+static_cast<int>(rng()%5),false,(i%4?optional<string>("2026-12-"+to_string(10+rng()%20)):nullopt)};
        auto reset=[&](){for(int i=0;i<n;++i)work[i]=input[i];};
        auto sort=[&](const string& algorithm){reset();return measure([&](){sortTaskArray(work.get(),n,"priority",algorithm,true);});};
        double quick=sort("quick");for(int i=0;i<n;++i)reference[i]=work[i];
        auto verify=[&](){for(int i=0;i<n;++i)if(work[i].id!=reference[i].id)throw runtime_error("Sort results differ");};
        double insertion=sort("insertion");verify();double merge=sort("merge");verify();
        int matches=0,binary=0;
        double lin=measure([&](){matches=filterTasks(input.get(),n,nullopt,0,linear.get(),"needle");});
        reset();double bin=measure([&](){binary=binaryNameSearch(work.get(),n,"needle");});
        if(matches!=binary)throw runtime_error("Search counts differ");
        for(int i=0;i<matches;++i)if(linear[i].id!=work[i].id)throw runtime_error("Search results differ");
        reset();double topSort=measure([&](){topTasks(work.get(),n,10,false);});for(int i=0;i<10;++i)reference[i]=work[i];
        reset();double topBst=measure([&](){topTasks(work.get(),n,10,true);});for(int i=0;i<10;++i)if(work[i].id!=reference[i].id)throw runtime_error("Top-N results differ");
        cout<<n<<','<<quick<<','<<insertion<<','<<merge<<','<<lin<<','<<bin<<','<<topSort<<','<<topBst<<endl;
    }
}
