#ifndef Utils_H
#define Utils_H

#include "ns3/object.h"
#include "ns3/ptr.h"
#include <vector>
#include <map>
#include <string>
#include <cstdint>
#include "ns3/network-monitor.h"
#include "ns3/network-path.h"
#include "ns3/work-queue-element.h"
#include "ns3/utility-function.h"

namespace ns3 {

// 定义 Utils 类（继承自 Object）
class ScheduleUtils : public Object {
public:
      

    // 构造函数
    ScheduleUtils();

    // 辅助函数：计算arrivalTime所属的区间索引（最高位1的位置）
    std::vector<std::vector<Ptr<WQE>>> static splitWQE(std::vector<Ptr<WQE>>& input, uint32_t len);

    // 计算前N个最大weight的WQE对象
    std::vector<Ptr<WQE>> static getTopNValue(std::vector<Ptr<WQE>> wqes);

    void static removeDuplicatesFast(std::vector<Ptr<WQE>>& target, 
        const std::vector<Ptr<WQE>>& reference);
    };
}

#endif // Utils_H
