#ifndef Utility_Function_H
#define Utility_Function_H

#include "ns3/object.h"
#include "ns3/ptr.h"
#include <vector>
#include <map>
#include <string>
#include <cstdint>

namespace ns3 {

// 定义 UtilityFunction 类（继承自 Object）
class UtilityFunction : public Object {
public:
      double k;
      double ln;

    // 构造函数
    UtilityFunction();
    UtilityFunction(double k_value, double ln_value);
    UtilityFunction(double k_value);
    // 打印路径信息
    void print() const;

    double compute(uint32_t weight, uint32_t deadLine, uint32_t completionTime);
    double compute(uint32_t size, uint32_t carryTime);
};
}

#endif // Utility_Function_H
