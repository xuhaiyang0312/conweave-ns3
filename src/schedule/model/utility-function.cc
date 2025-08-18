
#include "ns3/settings.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
#include "utility-function.h"

using namespace ns3;
using namespace std;


namespace ns3 {
  UtilityFunction::UtilityFunction() : k(0.2), ln(log(19)){}
  UtilityFunction::UtilityFunction(double k_value, double ln_value){
    k = k_value;
    ln = ln_value;
  }
  UtilityFunction::UtilityFunction(double k_value){
    k = k_value;
  }
      // 打印函数
      void UtilityFunction::print() const {
        std::cout << "UtilityFunction: [AT: " << k 
                  << ", ln: " << ln <<"]\n";
    }
   double UtilityFunction::compute(uint32_t weight, uint32_t deadLine, uint32_t completionTime){
    // double value =0.5*weight + 0.5 * weight/(1+ exp( k * completionTime - k*deadLine - ln ));
    double value =0.5*weight + 0.5 * weight/(1+ exp( k * completionTime - k*deadLine - ln ));
        return value;
   }
   double UtilityFunction::compute(uint32_t size, uint32_t carryTime){
    // double value =0.5*weight + 0.5 * weight/(1+ exp( k * completionTime - k*deadLine - ln ));
    // double value = k  * carryTime + (size<10000?10000:size) * 10;
    double value = k  * carryTime + (size<10000?10000:size) * 10;
    // double value = k  * carryTime + (size<1000?1000:size) *10;
    // double value = k  * carryTime + (size<1000?1000:size) *log(size);
    // double value = k  * carryTime + (size<1048?1048:size) ;
        return value;
   }

  //  double UtilityFunction::compute(uint32_t size, uint32_t arrivalTime, uint32_t completionTime){
  //   // double value =0.5*weight + 0.5 * weight/(1+ exp( k * completionTime - k*deadLine - ln ));
  //   double value =0.5*size + 0.5 * size/(1+ exp( k * completionTime - k*arrivalTime - ln ));
  //       return value;
  //  }

};
