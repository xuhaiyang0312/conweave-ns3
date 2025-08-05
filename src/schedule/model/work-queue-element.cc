#include "ns3/settings.h"


#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
#include "network-monitor.h"
#include "work-queue-element.h"

using namespace ns3;
using namespace std;
namespace ns3 {

  WQE::WQE() : arrivalTime(0), deadLine(0), weight(0),state(0),completionTime(0),realStartTime(0),realSemiCompletionTime(0) {}

      // 打印函数
      void WQE::print() const {
        std::cout << "WQE: [Id: " << id 
                  << ", AT: " << arrivalTime 
                  << ", DL: " << deadLine 
                  << ", W: " << weight 
                  << ", SRC: " << src 
                  << ", DST: " << dst << "]\n";
    }
}