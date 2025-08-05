#ifndef WORK_QUEUE_ELEMENT_H
#define WORK_QUEUE_ELEMENT_H

#include "ns3/object.h"
#include "ns3/ptr.h"
#include <vector>
#include <map>
#include <string>
#include <cstdint>
#include "network-monitor.h"

namespace ns3 {

// 定义 UtilityFunction 类（继承自 Object）
class WQE : public Object {
public:
    uint32_t id;
    uint32_t size;
    uint32_t arrivalTime; 
    //上一次调度的时刻
    uint32_t lastScheduleTime;
    uint32_t deadLine;
    uint32_t weight;
    uint32_t src;
    uint32_t dst;
    uint32_t pg;
    uint32_t sport;
    uint32_t dport;

    //调度属性
    uint32_t startTime;
    uint32_t completionTime;
    Ptr<NetworkPath> targetPath;

    //运行结果
    uint32_t realStartTime;
    uint32_t realSemiCompletionTime;
    uint32_t realFullCompletionTime;

    /*0: todo 1:ready 2.running 3: semi-completion 4: full-completion */
    uint8_t state; 

    typedef Callback<void, Ptr<Packet>, CustomHeader&, uint32_t, uint32_t> SwitchSendCallback;

    // 构造函数
    WQE();
    
    // 打印路径信息
    void print() const;

};
}

#endif
