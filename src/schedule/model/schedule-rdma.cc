#include <ns3/assert.h>
#include <ns3/rdma-client-helper.h>
#include <ns3/rdma-client.h>
#include <ns3/rdma-driver.h>
#include <ns3/rdma.h>
#include <ns3/sim-setting.h>
#include <ns3/switch-node.h>

#include "ns3/applications-module.h"
#include "ns3/broadcom-node.h"
#include "ns3/conga-routing.h"
#include "ns3/conweave-voq.h"
#include "ns3/core-module.h"
#include "ns3/error-model.h"
#include "ns3/global-route-manager.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/letflow-routing.h"
#include "ns3/packet.h"
#include "ns3/point-to-point-helper.h"
#include "ns3/qbb-helper.h"
#include "ns3/qbb-net-device.h"
#include "ns3/rdma-hw.h"
#include "ns3/settings.h"

#include "ns3/network-monitor.h"
#include "ns3/network-path.h"
#include "ns3/credit-entity.h"
#include "ns3/work-queue-element.h"
#include "ns3/utility-function.h"
#include "ns3/schedule-utils.h"
#include "ns3/schedule-rdma.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
#include <stdexcept>
#include <random>
using namespace std;
using namespace ns3;
// struct Instance : public Object{
//   uint32_t roundMax;
//   vector<Ptr<WQE>> WQEList ;
  
//   Instance() : roundMax(0), WQEList() {}

//   // 打印函数
//   void print() const {
//     std::cout << "Instance: [RoundMax: " << roundMax 
//               << ", WQEs:\n";
              
//     for (const auto& wqe : WQEList) {
//         std::cout << "  ";
//         wqe->print();
//     }
//     std::cout << "]\n";
//   }

// };

//   // 结果结构体，包含所有初始化后的数据
// struct Result {
//     std::vector<Ptr<WQE>> WQEs;
//     std::vector<Ptr<NetworkPath>> paths;
//     Ptr<NetworkMonitor> networkMonitor;
//     std::vector<Ptr<Instance>> instances;
// } result;

// // 初始化函数
// Result initData() {
//   // 1. 初始化5个WQE结构体
//   for (int i = 0; i < 5; i++) {
//     Ptr<WQE> wqe = CreateObject<WQE>();
//       wqe->id = i;
//       wqe->size = 512 * 1024;
//       wqe->arrivalTime = i * 100;
//       wqe->deadLine = i * 200 + 500;
//       wqe->weight = i + 500 ;
//       wqe->src = i;
//       wqe->dst = 10;
//       result.WQEs.push_back(wqe);
//   }

//     // 2. 初始化5个NetworkPath结构体
//     for (int i = 0; i < 11; i++) {
//       Ptr<NetworkPath> path = CreateObject<NetworkPath>();
//       path->id = i;
//       path->src = i ;
//       path->dst = 10;
//       path->velocity = 1024 *1024;
      
//       // 添加3-5个历史记录
//       for (int j = 0; j < 3 + (i % 3); j++) {
//           path->vHistory.push_back(j * 10 + i);
//       }
//       result.paths.push_back(path);
//     }


//   // 3. 初始化Network结构体
//   result.networkMonitor = CreateObject<NetworkMonitor>();
//   // 网络包含所有路径
//   for (const auto& path : result.paths) {
//     result.networkMonitor->pathList.push_back(path);
//   }
//   result.networkMonitor->pathNum = result.paths.size();
//   result.networkMonitor->convertToMap();


  
//   // // 4. 初始化5个Instance结构体
//   // for (int i = 0; i < 5; i++) {
//   //   Ptr<Instance> inst = CreateObject<Instance>();
//   //     inst->roundMax = 1000 + i * 200;
      
//   //     // 每个实例包含2-4个WQE
//   //     for (int j = 0; j < 2 + (i % 3); j++) {
//   //         uint32_t index = (i + j) % result.WQEs.size();
//   //         inst->WQEList.push_back(result.WQEs[index]);
//   //     }
//   //     result.instances.push_back(inst);
//   // }

//   return result;
// }

// // ===================== 遍历输出函数 =====================

// // 遍历WQE向量（索引方式）[6,8](@ref)
// void printWQEs(const std::vector<Ptr<WQE>>& wqes) {
//   std::cout << "\n===== Printing WQEs (Index) =====" << std::endl;
//   for (size_t i = 0; i < wqes.size(); ++i) {
//       std::cout << "WQE #" << i + 1 << ": ";
//       wqes[i]->print();
//   }
// }

// // 遍历NetworkPath向量（范围for循环）[6,7](@ref)
// void printNetworkPaths(const std::vector<Ptr<NetworkPath>>& paths) {
//   std::cout << "\n===== Printing NetworkPaths (Range-based for) =====" << std::endl;
//   for (const auto& path : paths) {
//       path->print();
//   }
// }

// // 遍历Network向量（迭代器方式）[6,7](@ref)
// void printNetworks(const std::vector<Ptr<NetworkMonitor>>& networks) {
//   std::cout << "\n===== Printing Networks (Iterator) =====" << std::endl;
//   for (auto it = networks.begin(); it != networks.end(); ++it) {
//       (*it)->print();
//   }
// }

// // 遍历Instance向量（Lambda表达式）[6,8](@ref)
// void printInstances(const std::vector<Ptr<Instance>>& instances) {
//   std::cout << "\n===== Printing Instances (Lambda) =====" << std::endl;
//   std::for_each(instances.begin(), instances.end(), [](const Ptr<Instance> inst) {
//       inst->print();
//   });
// }
namespace ns3 {
    TypeId ScheduleRDMA::GetTypeId (void)
    {
        static TypeId tid = TypeId ("ns3::ScheduleRDMA")
            .SetParent<Object> ();
        return tid;
    }
    ScheduleRDMA::ScheduleRDMA() : WQEs(),network(), uf(), roundMax(10), C(0), Cflag(true), curRound(0){}
    // ScheduleRDMA::ScheduleRDMA() {
    //     network = CreateObject<NetworkMonitor>();
    //     uf = CreateObject<UtilityFunction>();
    // }
    
/**
 * 生成区间 [a, b] 内的 n 个不重复随机正整数
 * @param a 区间最小值（包含）
 * @param b 区间最大值（包含）
 * @param n 需要生成的随机数数量
 * @return 包含 n 个不重复随机数的 vector
 * @throws std::invalid_argument 输入参数无效时抛出异常
 */
std::vector<uint32_t> generate_unique_random(uint32_t a, uint32_t b, uint32_t n) {
    // 1. 验证参数合法性
    if (a > b) {
        throw std::invalid_argument("Invalid range: a must be <= b");
    }
    const uint32_t total_numbers = b - a + 1;
    if (n > total_numbers) {
        throw std::invalid_argument("n exceeds available numbers in range");
    }

    // 2. 创建包含 [a, b] 所有整数的数组
    std::vector<uint32_t> all_numbers;
    all_numbers.reserve(total_numbers);  // 预分配内存提升性能
    for (uint32_t i = a; i <= b; ++i) {
        all_numbers.push_back(i);
    }

    // 3. 使用 Fisher-Yates 洗牌算法打乱顺序
    std::random_device rd;      // 硬件随机源
    std::mt19937 gen(rd());     // 梅森旋转引擎（64位可改用 mt19937_64）
    std::shuffle(all_numbers.begin(), all_numbers.end(), gen);

    // 4. 取前 n 个元素
    return std::vector<uint32_t>(all_numbers.begin(), all_numbers.begin() + n);
}

uint32_t getIdleStartTime(Ptr<WQE> wqe, Ptr<NetworkPath> path){
    uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
    uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
    std::string idleKey = path->getIdleKey(wqe->src,dstTorId,path->id);
    if(path->idleStartTime.find(idleKey) == path->idleStartTime.end()){
        return 0;
    }else{
        return path->idleStartTime[idleKey];
    }
}

int getRand(int min, int max) {
    return (rand() % (max - min + 1)) + min;
}

uint32_t EcmpHash(const uint8_t *key, size_t len, uint32_t seed) {
    uint32_t h = seed;
    if (len > 3) {
        const uint32_t *key_x4 = (const uint32_t *)key;
        size_t i = len >> 2;
        do {
            uint32_t k = *key_x4++;
            k *= 0xcc9e2d51;
            k = (k << 15) | (k >> 17);
            k *= 0x1b873593;
            h ^= k;
            h = (h << 13) | (h >> 19);
            h += (h << 2) + 0xe6546b64;
        } while (--i);
        key = (const uint8_t *)key_x4;
    }
    if (len & 3) {
        size_t i = len & 3;
        uint32_t k = 0;
        key = &key[i - 1];
        do {
            k <<= 8;
            k |= *key--;
        } while (--i);
        k *= 0xcc9e2d51;
        k = (k << 15) | (k >> 17);
        k *= 0x1b873593;
        h ^= k;
    }
    h ^= len;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}

union {
    uint8_t u8[4 + 4]; 
    //srcIp + dstIp
    uint32_t u32[2];    
} buf;

uint32_t keep_highest_bit(uint32_t a) {
    if (a == 0) return 0;    // 处理0的特殊情况
    uint32_t temp = a;
    temp |= temp >> 1;        // 传播最高位到相邻位
    temp |= temp >> 2;        // 覆盖4位范围
    temp |= temp >> 4;        // 覆盖8位范围
    temp |= temp >> 8;        // 覆盖16位范围
    temp |= temp >> 16;       // 覆盖32位范围
    return temp ^ (temp >> 1); // 异或操作提取最高位
}

uint32_t keep_highest_decimal_digit(uint32_t a) {
    if (a == 0) return 0; // 处理 0 的特殊情况

    // 计算十进制位数（整数部分）
    int num_digits = static_cast<int>(std::log10(a)) + 1; 
    
    // 计算最高位权重（10^(位数-1)）
    uint32_t base = static_cast<uint32_t>(std::pow(10, num_digits - 1)); 
    
    // 提取最高位数字并构造结果
    return (a / base) * base; 
}

std::vector<Ptr<WQE>> ScheduleRDMA::RoundbyRound(uint32_t round){
    // cout<<"Schedule node "<<node->GetId()<<"\n";
    needTimeSlot = false;
    bool newWQE = false;
    std::vector<Ptr<WQE>> finishedWQEList;
    // if(round == 0){
        for(auto wqe : WQEs){
            if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
                // arrivedWQEs.push_back(wqe);
                addArrivedWQE(wqe);
                auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
                WQEs.erase(it);
                newWQE = true;
            }else{
                break;
            }
        }
    // }

    // if(!newWQE && !Cflag){
    //     // cout<<"没有任务到达，资源回收，返回空\n";
    //     curRound++;
    //     return finishedWQEList;
    // }
    Cflag = false;
    if(arrivedWQEs.empty()){
        //没有任务到达，返回空集合
        curRound = 0;
        return finishedWQEList;
    }
    if(C == 0){
        //没有资源，返回空集合
        return finishedWQEList;
    }
    vector<Ptr<WQE>> curWQEList = arrivedWQEs;
    std::map<std::string,uint32_t> carryTimeMap;
    std::map<uint32_t,uint32_t> loadMap;
    // for(uint32_t i = 0;i<buckets.size();i++){ 
    //   std::cout<<"\n ===== Round "<< i <<" ===== \n";
    //   std::vector<Ptr<WQE>> list = buckets[i];
    //   for(uint32_t j = 0; j< list.size();j++){
    //     Ptr<WQE> wqe = list[j];
    //     std::cout << "  ";
    //     wqe->print();
    //   }
    // }
    //计算前C个最大WQE的权重和，用作fJ
    std::vector<Ptr<WQE>> sortedWQEs = ScheduleUtils::getTopNValue(arrivedWQEs);
    uint32_t topCValue = 0;
    for(uint32_t i = 0; i<sortedWQEs.size() && i<C;i++){
        topCValue += sortedWQEs[i]->weight;
    }
    uint32_t f_J = topCValue;
    //计算最小的WQE权重，作为f_{min}
    uint32_t f_min = sortedWQEs[sortedWQEs.size()-1]->weight;
    assert(f_J >= f_min);
    //计算lambda = 1 + 
    //遍历可选的路径，计算单位时间最短效用函数
    double f_max = 0.0;
    uint32_t realPktSize = Settings::packet_payload + 48;
    for(auto it = arrivedWQEMap.begin();it!=arrivedWQEMap.end();it++){
        // uint32_t dstTorId = it->first;
        std::multimap<uint32_t, ns3::Ptr<ns3::WQE>, std::less<uint32_t>> wqeMap = it->second;
        // for(auto itt = wqeMap.begin();itt!=wqeMap.end();itt++){
            // Ptr<WQE> wqe = itt->second;
            if(wqeMap.size()==0){
                continue;
            }
            // Ptr<WQE> wqe = (wqeMap.begin())->second;
            Ptr<WQE> wqe = (wqeMap.rbegin())->second;
        // }
    // for(uint32_t i = 0; i <arrivedWQEs.size(); i++){
        // Ptr<WQE> wqe = arrivedWQEs[i];
        // if(round == 0 ){
        //     needTimeSlotSet.insert(wqe->id);
        // }else{
        //     if(needTimeSlotSet.find(wqe->id) == needTimeSlotSet.end()){
        //         continue;
        //     }
        // }

        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        std::string key = this->network->getPathKey(srcTorId,dstTorId);
        //获取目的地和其Tor之间的带宽
        double hostTorRate = DynamicCast<QbbNetDevice>(node->GetDevice(1))->GetDataRate().GetBitRate() / 1000000000;
        Ptr<Node> dstNode = nodeMap[wqe->dst];
        Ptr<Node> srcNode = nodeMap[wqe->src];
        double dstTorRate = DynamicCast<QbbNetDevice>(dstNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000;
        Ptr<SwitchNode> srcTorNode = DynamicCast<SwitchNode>(nodeMap[srcTorId]);
        Ptr<SwitchNode> dstTorNode = DynamicCast<SwitchNode>(nodeMap[dstTorId]);
        // uint32_t pktType = wqe->pg;//数据报
        // if(wqe->id == 1476){
        //     std::cout<<"123\n";
        // }
        uint32_t pktSize = ceil((wqe->size+0.0)/Settings::packet_payload);

        if(srcTorId == dstTorId){
            // double torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
        //     uint32_t carryTime = std::ceil(double(wqe->size * 8) / torRate);
        //     uint32_t lat = srcTorNode->GetPktDelay(pktType, pktSize);
        //     carryTime += (std::ceil(double(realPkySize * 8) / hostTorRate));
        //     carryTime += (std::ceil(double(realPkySize * 8) / dstTorRate));
        //     carryTime += (1000) * 2;

        }
        
        // uint32_t pktSize = wqe->size;
        // uint32_t pktSize = wqe->size + ceil(wqe->size/Settings::packet_payload) * 14;
        
        //更新速率
        if(network->pathMap.find(key) == network->pathMap.end()){
            assert(network->pathMap.find(key) != network->pathMap.end());
            continue;
        }else{
            std::map<uint32_t, Ptr<NetworkPath>> pathList = network->pathMap[key];
            // uint32_t carryTime_min = pow(2,roundMax);
            uint32_t least_carryTime = UINT32_MAX;
            for(auto &pair : pathList){
                uint32_t latency = 0;
                Ptr<NetworkPath> path = pair.second;
                std::string idleKey = path->getIdleKey(wqe->src,dstTorId,path->id);
                // if(!path->isValiable(idleKey)){
                    // continue;
                // }
                uint32_t pathId = path->id;
                std::vector<double> bwVec;
                Ptr<SwitchNode> curNode = srcTorNode;
                Ptr<Node> lastNode = srcNode;
                uint32_t loadSize = getIdleStartTime(wqe,path);
                // uint32_t torLatency = curNode->GetTorDelay(wqe->src,wqe->size);
                // latency +=torLatency;
                for(uint32_t k = 0 ;k<5;k++){
                    uint32_t pktType = Settings::nbr2id[curNode->GetId()][lastNode->GetId()];//inDev
                    if(curNode->GetId() == dstTorNode->GetId()){
                        //获取目的地和其Tor之间的带宽
                        // double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000;
                        // bwVec.push_back(dstTorRate);
                        // double tp = curNode->GetAvePktTp(pktType);
                        // bwVec.push_back(tp);
                        // uint32_t latt = curNode->GetPktDelay(pktType, wqe->size + loadSize);
                        uint32_t latt = curNode->GetPktDelay(pktType, loadSize);
                        // uint32_t latt = curNode->GetAvePktDelay(pktType);
                        latency+=latt;
                        break;
                    }
                    // double tp = curNode->GetAvePktTp(pktType);
                    // bwVec.push_back(tp);
                    // uint32_t lat = curNode->GetPktDelay(pktType, wqe->size + loadSize);
                    uint32_t lat = curNode->GetPktDelay(pktType, loadSize);
                    // uint32_t lat = curNode->GetAvePktDelay(pktType);
                    latency+=lat;
                    //获取每个路径的实时速率
                    uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
                    Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
                    Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                    uint32_t rate = dev->GetDataRate().GetBitRate()/ 1000000000;
                    bwVec.push_back(rate);//每条链路的带宽 bit / ns
                    // latency += (std::ceil(double(realPktSize * 8) / rate));
                    Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
                    if(devChannel == dev ){
                        devChannel =   channel->GetDevice(1);
                    }
                    Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
                    // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
                    lastNode = curNode;
                    curNode = nextNode;

                }

                // Ptr<NetworkPath> path = pair.second;
                if(srcTorId == dstTorId){
                    path->velocity = UINT32_MAX;
                }
                // double v = path->velocity;

                // double torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
                // bwVec.push_back(torRate);
                // v = min(v,torRate);
                // //两个host节点和tor之间的带宽算进去
                // v = min(v,min(hostTorRate,dstTorRate));
                // uint32_t carryTime = std::ceil(double(wqe->size * 8) / v) ;
                // uint32_t carryTime = std::ceil(double(wqe->size * 8) / torRate);
                // latency+= std::ceil(double(wqe->size * 8) / torRate);
                // for(auto velocity : bwVec){
                //     latency += (std::ceil(double(realPkySize * 8) / velocity));
                // }
                // latency += (std::ceil(double(realPktSize * 8) / hostTorRate));
                // latency += (std::ceil(double(realPktSize * 8) / dstTorRate));
                latency += (path->delay ) * (path->hopNum + 2);
                latency*=0.001;
                // double tp = *min_element(bwVec.begin(),bwVec.end());
                
                // if(wqe->size>100000){
                //     std::cout<<"123\n";
                // }
                // uint32_t carryTime = max(uint32_t(ceil(wqe->size / tp)) , latency);
                // uint32_t carryTime = (uint32_t(ceil(wqe->size / tp)) + latency);
                uint32_t carryTime = (latency==0?1:latency);

                carryTime = keep_highest_decimal_digit(carryTime);

                if(carryTime < least_carryTime){
                    least_carryTime = carryTime;
                }
                // Ptr<RdmaHw> hw= srcNode->GetObject<RdmaDriver>()->m_rdma;
                // uint64_t qpKey = hw->GetQpKey(dstIp,wqe->sport,wqe->dport,wqe->pg);
                // Ptr<RdmaQueuePair> qp = hw->GetQp(qpKey);
                // if(qp!=NULL){
                //     carryTime = max(uint32_t(ceil(wqe->size/qp->mlx.m_targetRate.GetBitRate()/1000000000.0)) , latency);
                // }

                // uint32_t idleTime = getIdleStartTime(wqe,path);
                // uint32_t st = Simulator::Now().GetTimeStep();
                // uint32_t ct = std::max(idleTime,st) + carryTime ;
                // uint32_t idleTime = getIdleStartTime(wqe,path);
                // uint32_t st = std::max(idleTime,wqe->arrivalTime);
                // st = std::max(uint32_t(Simulator::Now().GetTimeStep()), st);
                // // uint32_t ct = st + carryTime;
                // uint32_t ct = st + carryTime;
                
                std::string carryTimeKey = std::to_string(wqe->src)+","+std::to_string(dstTorId)+","+std::to_string(pathId);

                carryTimeMap[carryTimeKey] = carryTime;
                // uint32_t load = path->getLoad(idleKey);
                // loadMap[pathId] = load;
                // if(carryTime<carryTime_min){
                //     carryTime_min = carryTime;
                // }
                // double f = uf->compute(wqe->weight,wqe->deadLine,ct) / carryTime;
                // double f = uf->compute(wqe->size,ct -  wqe->arrivalTime) / carryTime;
                double f = uf->compute(wqe->size,carryTime) / carryTime;
                // double f = uf->compute(wqe->size,ct -  wqe->lastScheduleTime) / carryTime;
                if(f_max<f){
                    f_max = f;
                }
            }

        }
    // }
    }
    double lambda = std::max(1 +f_max,2.0);
    //计算A_3的approximation rate   gamma = 2 log lambda
    double gamma  = 2 * log(lambda);
    //计算IntervalNum = \alpha = \lfloor \frac{\log f(J) - \log f_{min}}{\log \lambda - \log (\lambda -1 )} \rfloor +1 
    uint32_t intervalNum = floor( (log(f_J) - log (f_min)) / (log(gamma) - log(gamma -1))) + 1;
    // cout<<Simulator::Now()<<" f_J = "<<f_J << "  f_min = "<<f_min<<" lambda ="<<lambda <<"\n";
    // std::vector<std::vector<Ptr<WQE>>> buckets = ScheduleUtils::splitWQE(arrivedWQEs,roundMax);
    
    // uint32_t C_count = 0; //同一个round里的wqe共享一个price
    // cout<<" ===== Round "<<i<<" ===== \n";
    // if(C<=C_count){
    //     break;
    // }
    
    // curWQEList.clear();
    // curWQEList.insert(curWQEList.end(),unfinishedWQEList.begin(),unfinishedWQEList.end());
    // ScheduleUtils::removeDuplicatesFast(curWQEList,finishedWQEList);
    // curWQEList.insert(curWQEList.end(),buckets[i].begin(),buckets[i].end());
    // if(curWQEList.size()==0){
        // continue;
    // }
    // for(uint32_t j = 0; j<intervalNum;j++){
    // cout<<" ===== Interval = "<<intervalNum<<" ===== \n";
    // if(network->totalWQENum >=C){
    //     break;
    // }
    // double price = pow(lambda, double(Capacity - C) / double(Capacity));
    // cout<<Simulator::Now()<<": Round "<<round<<" price = pow("<< lambda <<","<<Capacity +C_count- C<<" / "<<Capacity <<") = "<<price<< " Scheduled_WQE_num = "<<network->totalWQENum<<"\n";
    // uint32_t timeSlot_max = Simulator::Now().GetNanoSeconds()+(intervalNum) * pow(2,round)*1000; //微秒级调度
    // cout<<Simulator::Now()<<": Round "<<curRound<<" price = pow("<< lambda <<","<<Capacity +C_count- C<<" / "<<Capacity <<") = "<<price<< " Scheduled_WQE_num = "<<network->totalWQENum<<"\n";
    uint32_t timeSlot_max = Simulator::Now().GetNanoSeconds()+(intervalNum) * (pow(2,curRound)-curRound)*1000; //微秒级调度
    for(auto it = arrivedWQEMap.begin();it!=arrivedWQEMap.end();it++){
        // uint32_t dstTorId = it->first;
        std::multimap<uint32_t, ns3::Ptr<ns3::WQE>, std::less<uint32_t>> wqeMap = it->second;
        // std::set<uint32_t> unPathList; //不可用的路径列表
        for(auto itt = wqeMap.begin();itt!=wqeMap.end();itt++){
            Ptr<WQE> wqe = itt->second;
    // for(uint32_t k = 0; k <curWQEList.size(); k++){
        // cout<<" ===== WQE "<<curWQEList[k]->id<<" / "<<intervalNum<<" ===== \n";
        // curWQEList[k]->print();
        double mu_max = INT64_MIN;
        // if(network->totalWQENum >=C){
        //     break;
        // }
        Ptr<NetworkPath> path_target;
        // Ptr<WQE> wqe = curWQEList[k];
        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        std::string key = this->network->getPathKey(srcTorId,dstTorId);
        // std::string key = std::to_string(wqe->src) + "," + std::to_string(wqe->dst);
        if(network->pathMap.find(key) == network->pathMap.end() && srcTorId != dstTorId){
            assert(network->pathMap.find(key) != network->pathMap.end());
            continue;
        }else{
            // std::map<uint32_t, Ptr<NetworkPath>> pathList = network->pathMap[key];
            uint32_t ct_target = timeSlot_max;
            uint32_t st_target = timeSlot_max;
            uint32_t targetIndex = 0;
            std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];
            // if(pathList.size()>1 && pathList.size()  == unPathList.size()){
            //     break;
            // }
            // uint32_t robinIndex = getRand(0,pathList.size()-1);
            uint32_t robinIndex = 0;
            if(network->robinMap.find(key) != network->robinMap.end()){
                robinIndex = network->robinMap[key];
            }else{
                network->robinMap[key] = robinIndex;
            }
            //获取目的地和其Tor之间的带宽
            // double hostTorRate = DynamicCast<Qbb5NetDevice>(node->GetDevice(1))->GetDataRate().GetBitRate() / 1000000000;
            // Ptr<Node> dstNode = nodeMap[wqe->dst];
            // double dstTorRate = DynamicCast<QbbNetDevice>(dstNode->GetDevice(1))->GetDataRate().GetBitRate() / 1000000000;
            // for(uint32_t index = 0; index< pathList.size(); index++){
            needTimeSlot = true;
            // for(uint32_t index = 0; index< pathList.size(); index++){
            std::vector<uint32_t> pathIndexList = {0};
            if(pathList.size()>1){
                // if(selectedPath.find(wqe->dst)==selectedPath.end()){
                //     //初始化pathIndex
                //     pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                //     selectedPath[wqe->dst] = pathIndexList;
                // }else{
                //     pathIndexList = selectedPath[wqe->dst];
                // }
                // pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                //固定两个使用频率最高的路径+一条随机的临时路径
                if(selectedPathCount.find(dstTorId) == selectedPathCount.end()){
                    pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                }else{
                    std::map<uint32_t,uint32_t,std::greater<uint32_t>> map = selectedPathCount[dstTorId];
                    if(map.size()<3){
                        pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                    }else{
                        uint32_t count = 0;
                        pathIndexList.clear();
                        // 初始化最大和第二大元素的迭代器
                        auto max1 = map.end(); // 最大值
                        auto max2 = map.end(); // 第二大值

                        for (auto it = map.begin(); it != map.end(); ++it) {
                            // 情况1：当前值 > 最大值
                            if (max1 == map.end() || it->second > max1->second) {
                                max2 = max1;  // 原最大值降级为第二大值
                                max1 = it;    // 更新最大值
                            } 
                            // 情况2：当前值 > 第二大值（但 ≤ 最大值）
                            else if (max2 == map.end() || it->second > max2->second) {
                                max2 = it;   // 更新第二大值
                            }
                        }
                        pathIndexList.push_back(max1->first);
                        // // 初始化最大和第二大元素的迭代器
                        // auto min1 = map.end(); // 最大值
                        // auto min2 = map.end(); // 第二大值

                        // for (auto it = map.begin(); it != map.end(); ++it) {
                        //     // 情况1：当前值 > 最大值
                        //     if (min1 == map.end() || it->second < min1->second) {
                        //         min2 = min1;  // 原最大值降级为第二大值
                        //         min1 = it;    // 更新最大值
                        //     } 
                        //     // 情况2：当前值 > 第二大值（但 ≤ 最大值）
                        //     else if (min2 == map.end() || it->second < min2->second) {
                        //         min2 = it;   // 更新第二大值
                        //     }
                        // }
                        // pathIndexList.push_back(min1->first);
                        // for (std::map<uint32_t, uint32_t, std::greater<uint32_t>>::iterator it = map.begin(); it != map.end(); it++){
                        // // for(auto pair : map){
                        //     uint32_t pathIndex = it->first;
                        //     pathIndexList.push_back(pathIndex);
                        //     count++;
                        //     if(count==2){
                        //         break;
                        //     }
                        // }
                        // pathIndexList.push_back(max2->first);
                        // assert(map[pathIndexList[0]] >=map[pathIndexList[1]] );
                        //随机一个路径
                        uint32_t tempIndex = getRand(0,pathList.size()-1);
                        while(std::find(pathIndexList.begin(), pathIndexList.end(), tempIndex)!=pathIndexList.end()){
                            tempIndex = getRand(0,pathList.size()-1);
                        }
                        pathIndexList.push_back(tempIndex);
                        while(std::find(pathIndexList.begin(), pathIndexList.end(), tempIndex)!=pathIndexList.end()){
                            tempIndex = getRand(0,pathList.size()-1);
                        }
                        pathIndexList.push_back(tempIndex);
                    }
                }
            }
            // for(uint32_t index = 0; index< pathList.size(); index++){
            uint32_t leastCarryTime = -1;
            uint32_t leastCost = -1;
            uint32_t leastObj = -1;
            uint32_t leastLoad = -1;
            for(uint32_t a = 0;a<pathIndexList.size();a++){
                uint32_t index = pathIndexList[(a + 1)% pathIndexList.size()];
                Ptr<NetworkPath> path = pathList[index];
                // if(unPathList.find(path->id)!=unPathList.end()){
                //     continue;
                // }
                // Ptr<NetworkPath> path = pathList[(index + robinIndex)% pathList.size()];
                std::string idleKey = path->getIdleKey(wqe->src,dstTorId,path->id);
                // if(!path->isValiable(idleKey)){
                    // continue;
                // }
                uint32_t load = path->getLoad(idleKey);
                // assert(loadMap.find(path->id)!=loadMap.end());
                // uint32_t load = loadMap[path->id];
                if(load>=Capacity){
                    continue;
                }
                double price = pow(lambda, double(load) / double(Capacity));
                // auto &pair : pathList(qIndex + m_rrlast) % qCnt
                // Ptr<NetworkPath> path = pair.second;
                // double v = path->velocity;
                //两个host节点和tor之间的带宽算进去
                Ptr<SwitchNode> srcTorNode = DynamicCast<SwitchNode>(nodeMap[srcTorId]);
                double  torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
                // v = min(v,torRate);
                // v = min(v,min(hostTorRate,dstTorRate));
                // // uint32_t carryTime = std::ceil(double(wqe->size * 8) / v);
                // uint32_t carryTime = std::ceil(double(wqe->size * 8) / torRate);
                // for(auto velocity : path->velocityList){
                //     carryTime += (std::ceil(double(wqe->size * 8) / velocity));
                // }
                // carryTime += (std::ceil(double(wqe->size * 8) / hostTorRate));
                // carryTime += (std::ceil(double(wqe->size * 8) / dstTorRate));
                // carryTime += (path->delay ) * path->hopNum;

                uint32_t latency = 0;
                // std::string idleKey = path->getIdleKey(wqe->src,dstTorId,path->id);
                uint32_t pathId = path->id;
                std::vector<double> bwVec;
                Ptr<Node> dstNode = nodeMap[wqe->dst];
                Ptr<Node> srcNode = nodeMap[wqe->src];
                Ptr<SwitchNode> dstTorNode = DynamicCast<SwitchNode>(nodeMap[dstTorId]);
                Ptr<SwitchNode> curNode = srcTorNode;
                Ptr<Node> lastNode = srcNode;
                uint32_t loadSize = getIdleStartTime(wqe,path);
                for(uint32_t k = 0 ;k<5;k++){
                    uint32_t pktType = Settings::nbr2id[curNode->GetId()][lastNode->GetId()];//inDev
                    if(curNode->GetId() == dstTorNode->GetId()){
                        //获取目的地和其Tor之间的带宽
                        // double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000;
                        // bwVec.push_back(dstTorRate);
                        // double tp = curNode->GetAvePktTp(pktType);
                        // bwVec.push_back(tp);
                        // uint32_t latt = curNode->GetPktDelay(pktType, wqe->size + loadSize);
                        uint32_t latt = curNode->GetPktDelay(pktType,  loadSize);
                        // uint32_t latt = curNode->GetAvePktDelay(pktType);
                        latency+=latt;
                        break;
                    }
                    // double tp = curNode->GetAvePktTp(pktType);
                    // bwVec.push_back(tp);
                    // uint32_t lat = curNode->GetPktDelay(pktType, wqe->size + loadSize);
                    uint32_t lat = curNode->GetPktDelay(pktType, loadSize);
                    // uint32_t lat = curNode->GetAvePktDelay(pktType);
                    latency+=lat;
                    //获取每个路径的实时速率
                    uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
                    Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
                    Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                    uint32_t rate = dev->GetDataRate().GetBitRate()/ 1000000000;
                    bwVec.push_back(rate);//每条链路的带宽 bit / ns
                    // latency += (std::ceil(double(realPktSize * 8) / rate));
                    Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
                    if(devChannel == dev ){
                        devChannel =   channel->GetDevice(1);
                    }
                    Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
                    // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
                    lastNode = curNode;
                    curNode = nextNode;
                }
                if(srcTorId == dstTorId){
                    path->velocity = UINT32_MAX;
                }
                latency += (path->delay ) * (path->hopNum + 2);
                latency*=0.001;
                uint32_t carryTime = (latency==0?1:latency);
                carryTime = keep_highest_decimal_digit(carryTime);

                uint32_t st = Simulator::Now().GetTimeStep();
                uint32_t ct = st + carryTime * 1000 ;
                // uint32_t ct = st + carryTime;
                // uint32_t ct = std::max(idleTime,st ) + carryTime;
                
                if(ct>timeSlot_max){
                    // std::cout<<Simulator::Now().GetTimeStep()<<": ct = "<<ct << " timeSlot_max = "<<timeSlot_max<<"\n";
                    continue;
                }else{
                    needTimeSlot = false;
                    needTimeSlotSet.erase(wqe->id);
                }
                // double cost = (ct - st) * price;
                double cost = carryTime * price;
                // double ufv = uf->compute(wqe->weight,wqe->deadLine,ct);
                // double ufv = uf->compute(wqe->size,ct - wqe->arrivalTime);
                double ufv = uf->compute(wqe->size,carryTime);
                // double ufv = uf->compute(wqe->size,ct - wqe->lastScheduleTime);
                double mu = ufv - cost;
                // if(mu <= 0){
                //     unPathList.insert(path->id);
                // }
                if( mu > mu_max){
                    mu_max = mu;
                    path_target = path;
                    ct_target = ct;
                    st_target = st;
                    targetIndex = index;
                    leastCarryTime = carryTime;
                    leastCost = cost;
                    leastObj = ufv;
                    leastLoad = load;
                }
            }
            if(mu_max >= 0){
                //更新idleStartTime和totalWQENum
                // wqe->print();
                // cout<<" total_WQE_num = "<<network->totalWQENum<<" path_target = "<<path_target->id<<" ct_target = "<<ct_target<<"\n";
                // path_target->idleStartTime = ct_target;
                if(selectedPathCount.find(dstTorId) == selectedPathCount.end()){
                    std::map<uint32_t,uint32_t,std::greater<uint32_t>> map;
                    map[targetIndex] = 1;
                    selectedPathCount[dstTorId] = map;
                }else{
                    std::map<uint32_t,uint32_t,std::greater<uint32_t>>& map = selectedPathCount[dstTorId];
                    if(map.find(targetIndex)==map.end()){
                        map.insert(std::make_pair(targetIndex,1));
                    }else{
                        uint32_t targetIndexCount = map[targetIndex];
                        map.erase(targetIndex);
                        map.insert(std::make_pair(targetIndex,targetIndexCount+1));
                        // std::cout<<map[targetIndex]<<"\n";
                    }
                }
                std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
                // path_target->idleStartTime[idleKey] = ct_target;
                path_target->idleStartTime[idleKey] += wqe->size;
                network->robinMap[key]  = targetIndex + 1;
                network->totalWQENum ++;
                finishedWQEList.push_back(wqe);
                wqe->startTime = st_target;
                wqe->completionTime = ct_target;
                wqe->targetPath = path_target;
                // C_count++;
                // if(C<=C_count){
                //     break;
                // }
                path_target->increaseLoad(idleKey); 
            }else{
                if(leastCarryTime!=-1){
                    if(uint64_t(Simulator::Now().GetTimeStep()) % 10000 == 0){ //10us
                        std::cout<<Simulator::Now().GetTimeStep()<<" "<<wqe->id<<" "<<wqe->size<<" "<<wqe->src<<" "<<wqe->dst<<" "<<wqe->arrivalTime<<"\n";
                        std::cout<<"load = "<<leastLoad<<", carryTime ="<<leastCarryTime<<", cost = "<< leastCost <<", obj = "<< leastObj<<", mu_max = " <<mu_max<<"\n";
                    }
                }
            }
        }
        wqe->lastScheduleTime = Simulator::Now().GetTimeStep();
    }
}
    // }
    // CDecrement(C_count);
    curRound = (curRound+1)%roundMax+3;
    // std::sort(finishedWQEList.begin(), finishedWQEList.end(),
    //     [](const Ptr<WQE>& a, const Ptr<WQE>& b) {
    //         return a->startTime < b->startTime; // 按 startTime 升序
    //     }
    // );
    for(auto wqe : finishedWQEList){
        // auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
        // arrivedWQEs.erase(it); //下次不会再调度到这个任务
        deleteArrivedWQE(wqe);
        finishedWQEs.push_back(wqe);
        // network->robinMap[key] = targetIndex+1;
        // network->totalWQENum ++;
        wqe->state = 1;
    }
        //输出结果
        //   printWQEs(finishedWQEList);
        return(finishedWQEList);
}
std::vector<Ptr<WQE>> ScheduleRDMA::FCFS_ECMP(){
    std::vector<Ptr<WQE>> finishedWQEList;
    bool newWQE = false;
    for(auto wqe : WQEs){
        if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
            arrivedWQEs.push_back(wqe);
            auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
            WQEs.erase(it);
            newWQE = true;
        }else{
            break;
        }
    }
    // if(!newWQE && !Cflag){
    //     // cout<<"没有任务到达，资源回收，返回空\n";
    //     return finishedWQEList;
    // }
    // Cflag = false;

    for(auto wqe : arrivedWQEs){
        Ptr<NetworkPath> path_target;

        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        // std::string key = network->getPathKey(srcTorId,dstTorId);
        std::string key = network->getPathKey(srcTorId,dstTorId);

        // std::string robinKey = network->getPathKey(wqe->src,dstTorId);
        // uint32_t robinIndex = network->robinMap[robinKey];
        std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];
        
        buf.u32[0] = srcIp;
        buf.u32[1] = dstIp;
        uint32_t hashVal = EcmpHash(buf.u8,8,wqe->id);
        // uint32_t hashVal = EcmpHash(buf.u8,8,dstTorId);
        uint32_t idx = hashVal % pathList.size();


        // if(wqe->id==18){
            // idx = 1;
        // }
        // path_target = pathList[(robinIndex)% pathList.size()];
        path_target = pathList[idx];
        // network->robinMap[robinKey] ++;
        std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
        uint32_t load = path_target->getLoad(idleKey);
        if(load >= Capacity){
            continue;
        }
        // cout<<"("<< Capacity - C <<"/"<<Capacity<<")"<<" total_WQE_num = "<<network->totalWQENum<<"\n";
        wqe->startTime = Simulator::Now().GetTimeStep();
        wqe->state = 1;
        network->totalWQENum ++;
        finishedWQEList.push_back(wqe);
        path_target->increaseLoad(idleKey);
        wqe->targetPath = path_target;
    }

    // std::sort(finishedWQEList.begin(), finishedWQEList.end(),
    // [](const Ptr<WQE>& a, const Ptr<WQE>& b) {
    //     return a->startTime < b->startTime; // 按 startTime 升序
    // }
    // );
    for(auto wqe : finishedWQEList){
        auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
        arrivedWQEs.erase(it); //下次不会再调度到这个任务
        finishedWQEs.push_back(wqe);
        wqe->state = 1;
    }
    return(finishedWQEList);
}

std::vector<Ptr<WQE>> ScheduleRDMA::FCFS_RoundRobin(){
    std::vector<Ptr<WQE>> finishedWQEList;
    // bool newWQE = false;
    for(auto wqe : WQEs){
        if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
            arrivedWQEs.push_back(wqe);
            auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
            WQEs.erase(it);
            // newWQE = true;
        }else{
            break;
        }
    }
    // if(!newWQE && !Cflag){
    //     // cout<<"没有任务到达，资源回收，返回空\n";
    //     return finishedWQEList;
    // }
    // Cflag = false;

    for(auto wqe : arrivedWQEs){
        Ptr<NetworkPath> path_target;
        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        // std::string key = network->getPathKey(srcTorId,dstTorId);
        std::string key = network->getPathKey(srcTorId,dstTorId);
        

        std::string robinKey = network->getPathKey(wqe->src,wqe->dst);
        std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];
        if(network->robinMap.find(robinKey) == network->robinMap.end()){
            network->robinMap[robinKey] = getRand(0,pathList.size()-1);
            // network->robinMap[robinKey] = 0;
        }
        uint32_t robinIndex = network->robinMap[robinKey];
        // buf.u32[0] = srcIp;
        // buf.u32[1] = dstIp;
        // uint32_t hashVal = EcmpHash(buf.u8,8,wqe->src);
        // uint32_t idx = hashVal % pathList.size();


        path_target = pathList[(robinIndex)% pathList.size()];
        network->robinMap[robinKey] = (robinIndex+1)% pathList.size();
        std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
        uint32_t load = path_target->getLoad(idleKey);
        if(load >= Capacity){
            continue;
        }
        // path_target = pathList[robinIndex];
        // network->robinMap[robinKey] ++;
        

        // cout<<"("<< Capacity - C <<"/"<<Capacity<<")"<<" total_WQE_num = "<<network->totalWQENum<<"\n";
        wqe->startTime = Simulator::Now().GetTimeStep();
        wqe->state = 1;
        network->totalWQENum ++;
        finishedWQEList.push_back(wqe);
        // CDecrement(1);
        path_target->increaseLoad(idleKey);
        wqe->targetPath = path_target;
}

    // std::sort(finishedWQEList.begin(), finishedWQEList.end(),
    // [](const Ptr<WQE>& a, const Ptr<WQE>& b) {
    //     return a->startTime < b->startTime; // 按 startTime 升序
    // }
    // );
    for(auto wqe : finishedWQEList){
        auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
        arrivedWQEs.erase(it); //下次不会再调度到这个任务
        finishedWQEs.push_back(wqe);
        wqe->state = 1;
    }
    return(finishedWQEList);
}
std::vector<Ptr<WQE>> ScheduleRDMA::Non_delayScheduling(){
        std::vector<Ptr<WQE>> finishedWQEList;
        for(auto wqe : WQEs){
            if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
                arrivedWQEs.push_back(wqe);
                auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
                WQEs.erase(it);
                // newWQE = true;
            }else{
                break;
            }
        }
    
        for(auto wqe : arrivedWQEs){
            Ptr<NetworkPath> path_target;
            uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
            uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
            
            uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
            uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
            // std::string key = network->getPathKey(srcTorId,dstTorId);
            std::string key = network->getPathKey(srcTorId,dstTorId);
            
    
            std::string robinKey = network->getPathKey(wqe->src,dstTorId);
            std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];
            if(network->robinMap.find(robinKey) == network->robinMap.end()){
                network->robinMap[robinKey] = getRand(0,pathList.size()-1);
            }
            uint32_t robinIndex = network->robinMap[robinKey];

            std::vector<uint32_t> pathIndexList = {0};
            if(pathList.size()>1){
                // if(selectedPath.find(wqe->dst)==selectedPath.end()){
                //     //初始化pathIndex
                //     pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                //     selectedPath[wqe->dst] = pathIndexList;
                // }else{
                //     pathIndexList = selectedPath[wqe->dst];
                // }
                // pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                //固定两个使用频率最高的路径+一条随机的临时路径
                if(selectedPathCount.find(dstTorId) == selectedPathCount.end()){
                    pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                }else{
                    std::map<uint32_t,uint32_t,std::greater<uint32_t>> map = selectedPathCount[dstTorId];
                    if(map.size()<3){
                        pathIndexList = generate_unique_random(0,pathList.size()-1,3);
                    }else{
                        uint32_t count = 0;
                        pathIndexList.clear();
                        // 初始化最大和第二大元素的迭代器
                        auto max1 = map.end(); // 最大值
                        auto max2 = map.end(); // 第二大值

                        for (auto it = map.begin(); it != map.end(); ++it) {
                            // 情况1：当前值 > 最大值
                            if (max1 == map.end() || it->second > max1->second) {
                                max2 = max1;  // 原最大值降级为第二大值
                                max1 = it;    // 更新最大值
                            } 
                            // 情况2：当前值 > 第二大值（但 ≤ 最大值）
                            else if (max2 == map.end() || it->second > max2->second) {
                                max2 = it;   // 更新第二大值
                            }
                        }
                        pathIndexList.push_back(max1->first);
                        // // 初始化最大和第二大元素的迭代器
                        // auto min1 = map.end(); // 最大值
                        // auto min2 = map.end(); // 第二大值

                        // for (auto it = map.begin(); it != map.end(); ++it) {
                        //     // 情况1：当前值 > 最大值
                        //     if (min1 == map.end() || it->second < min1->second) {
                        //         min2 = min1;  // 原最大值降级为第二大值
                        //         min1 = it;    // 更新最大值
                        //     } 
                        //     // 情况2：当前值 > 第二大值（但 ≤ 最大值）
                        //     else if (min2 == map.end() || it->second < min2->second) {
                        //         min2 = it;   // 更新第二大值
                        //     }
                        // }
                        // pathIndexList.push_back(min1->first);
                        // for (std::map<uint32_t, uint32_t, std::greater<uint32_t>>::iterator it = map.begin(); it != map.end(); it++){
                        // // for(auto pair : map){
                        //     uint32_t pathIndex = it->first;
                        //     pathIndexList.push_back(pathIndex);
                        //     count++;
                        //     if(count==2){
                        //         break;
                        //     }
                        // }
                        // pathIndexList.push_back(max2->first);
                        // assert(map[pathIndexList[0]] >=map[pathIndexList[1]] );
                        //随机一个路径
                        uint32_t tempIndex = getRand(0,pathList.size()-1);
                        while(std::find(pathIndexList.begin(), pathIndexList.end(), tempIndex)!=pathIndexList.end()){
                            tempIndex = getRand(0,pathList.size()-1);
                        }
                        pathIndexList.push_back(tempIndex);
                        while(std::find(pathIndexList.begin(), pathIndexList.end(), tempIndex)!=pathIndexList.end()){
                            tempIndex = getRand(0,pathList.size()-1);
                        }
                        pathIndexList.push_back(tempIndex);
                    }
                }
            }

            uint32_t leastCarryTime = -1;
            // for(uint32_t a = 0;a<pathList.size();a++){
            //     Ptr<NetworkPath> path =pathList[(a + robinIndex)% pathList.size()];
            for(uint32_t a = 0;a<pathIndexList.size();a++){
                uint32_t index = pathIndexList[(a + 1)% pathIndexList.size()];
                Ptr<NetworkPath> path = pathList[index];
                std::string idleKey = path->getIdleKey(wqe->src,dstTorId,path->id);
                uint32_t load = path->getLoad(idleKey);
                if(load>=Capacity){
                    continue;
                }
                Ptr<SwitchNode> srcTorNode = DynamicCast<SwitchNode>(nodeMap[srcTorId]);
                double  torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
    

                uint32_t latency = 0;
                uint32_t pathId = path->id;
                std::vector<double> bwVec;
                Ptr<Node> dstNode = nodeMap[wqe->dst];
                Ptr<Node> srcNode = nodeMap[wqe->src];
                Ptr<SwitchNode> dstTorNode = DynamicCast<SwitchNode>(nodeMap[dstTorId]);
                Ptr<SwitchNode> curNode = srcTorNode;
                Ptr<Node> lastNode = srcNode;
                uint32_t loadSize = getIdleStartTime(wqe,path);
                for(uint32_t k = 0 ;k<5;k++){
                    uint32_t pktType = Settings::nbr2id[curNode->GetId()][lastNode->GetId()];//inDev
                    if(curNode->GetId() == dstTorNode->GetId()){
                        //获取目的地和其Tor之间的带宽
                        uint32_t latt = curNode->GetPktDelay(pktType,  loadSize);
                        // uint32_t latt = curNode->GetAvePktDelay(pktType);
                        latency+=latt;
                        break;
                    }
                    uint32_t lat = curNode->GetPktDelay(pktType, loadSize);
                    latency+=lat;
                    //获取每个路径的实时速率
                    uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
                    Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
                    Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                    uint32_t rate = dev->GetDataRate().GetBitRate()/ 1000000000;
                    bwVec.push_back(rate);//每条链路的带宽 bit / ns
                    // latency += (std::ceil(double(realPktSize * 8) / rate));
                    Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
                    if(devChannel == dev ){
                        devChannel =   channel->GetDevice(1);
                    }
                    Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
                    // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
                    lastNode = curNode;
                    curNode = nextNode;
                }
                latency += (path->delay ) * (path->hopNum + 2);
                latency*=0.001;
                uint32_t carryTime = (latency==0?1:latency);
                carryTime = keep_highest_decimal_digit(carryTime);

                if( carryTime < leastCarryTime){
                    path_target = path;
                    leastCarryTime = carryTime;
                }
            }
            if(leastCarryTime==-1){
                continue;
            }
            network->robinMap[robinKey] = (robinIndex+1)% pathList.size();
            wqe->startTime = Simulator::Now().GetTimeStep();
            wqe->state = 1;
            network->totalWQENum ++;
            finishedWQEList.push_back(wqe);
            // CDecrement(1);
            std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
            path_target->increaseLoad(idleKey);
            wqe->targetPath = path_target;
    }
    
        // std::sort(finishedWQEList.begin(), finishedWQEList.end(),
        // [](const Ptr<WQE>& a, const Ptr<WQE>& b) {
        //     return a->startTime < b->startTime; // 按 startTime 升序
        // }
        // );
        for(auto wqe : finishedWQEList){
            auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
            arrivedWQEs.erase(it); //下次不会再调度到这个任务
            finishedWQEs.push_back(wqe);
            wqe->state = 1;
        }
        return(finishedWQEList);
    }
std::vector<Ptr<WQE>> ScheduleRDMA::DirectSchedule(){
    std::vector<Ptr<WQE>> finishedWQEList;
    // bool newWQE = false;
    for(auto wqe : WQEs){
        if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
            arrivedWQEs.push_back(wqe);
            auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
            WQEs.erase(it);
            // newWQE = true;
        }else{
            break;
        }
    }
    for(auto wqe : arrivedWQEs){
        Ptr<NetworkPath> path_target;
        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        // std::string key = network->getPathKey(srcTorId,dstTorId);
        std::string key = network->getPathKey(srcTorId,dstTorId);
        
        std::string robinKey = network->getPathKey(wqe->src,wqe->dst);
        std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];
        if(network->robinMap.find(robinKey) == network->robinMap.end()){
            network->robinMap[robinKey] = getRand(0,pathList.size()-1);
            // network->robinMap[robinKey] = 0;
        }
        uint32_t robinIndex = network->robinMap[robinKey];
        path_target = pathList[(robinIndex)% pathList.size()];
        network->robinMap[robinKey] = (robinIndex+1)% pathList.size();
        std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
        uint32_t load = path_target->getLoad(idleKey);
        if(load >= Capacity){
            continue;
        }
        for(auto wqe : finishedWQEList){
            auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
            arrivedWQEs.erase(it); //下次不会再调度到这个任务
            finishedWQEs.push_back(wqe);
            wqe->state = 1;
        }
        return(finishedWQEList);
    }
}
std::vector<Ptr<WQE>> ScheduleRDMA::CreditSchedule(){
    std::vector<Ptr<WQE>> finishedWQEList;
    for(auto wqe : WQEs){
        if(Simulator::Now().GetNanoSeconds() >= wqe->arrivalTime){
            arrivedWQEs.push_back(wqe);
            auto it = remove(WQEs.begin(), WQEs.end(), wqe); 
            WQEs.erase(it);
        }else{
            break;
        }
    }
    for(auto wqe : arrivedWQEs){
        Ptr<NetworkPath> path_target;
        uint32_t srcIp = Settings::hostId2IpMap[wqe->src];
        uint32_t srcTorId = Settings::hostIp2SwitchId[srcIp];
        
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        // std::string key = network->getPathKey(srcTorId,dstTorId);
        std::string key = network->getPathKey(srcTorId,dstTorId);
        std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];

        std::string robinKey = network->getPathKey(wqe->src,wqe->dst);
        if(network->robinMap.find(robinKey) == network->robinMap.end()){
            network->robinMap[robinKey] = getRand(0,pathList.size()-1);
            // network->robinMap[robinKey] = 0;
        }
        uint32_t robinIndex = network->robinMap[robinKey];
        if(Settings::lb_mode != 0){
            path_target = pathList[(robinIndex)% pathList.size()];
        }else{
            buf.u32[0] = srcIp;
            buf.u32[1] = dstIp;
            uint32_t hashVal = EcmpHash(buf.u8,8,wqe->id);
            uint32_t idx = hashVal % pathList.size();
            path_target = pathList[idx];
        }
        std::string idleKey = path_target->getIdleKey(wqe->src,dstTorId,path_target->id);
        Ptr<CreditEntity> crediteEntity = path_target->getCreditData(idleKey);
        bool flag = crediteEntity->credit_SmartPostSend();
        network->robinMap[robinKey] = (robinIndex+1)% pathList.size();
        if(!flag){
            continue;
        }
        wqe->startTime = Simulator::Now().GetTimeStep();
        wqe->state = 1;
        network->totalWQENum ++;
        finishedWQEList.push_back(wqe);
        
        wqe->targetPath = path_target;
    }
    for(auto wqe : finishedWQEList){
        auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe);
        arrivedWQEs.erase(it); //下次不会再调度到这个任务
        finishedWQEs.push_back(wqe);
        wqe->state = 1;
    }
    return(finishedWQEList);
}

std::vector<Ptr<WQE>> ScheduleRDMA::schedule(){
    std::vector<Ptr<WQE>> finishedWQEList;
    switch (schedulePolicy)
    {
    case 0:
        // needTimeSlot = true;
        // needTimeSlotSet.clear();
        // // Round-by-Round
        // for(uint32_t round = 0;round<roundMax && needTimeSlot ;round++){
        //     std::vector<Ptr<WQE>> list =  RoundbyRound(round);
        //     for(auto wqe: list){
        //         finishedWQEList.push_back(wqe);
        //     }
        //     if(arrivedWQEs.empty()){
        //         break;
        //     }
        // }
        // return finishedWQEList;
        
        finishedWQEList =  RoundbyRound(1);
        return finishedWQEList;
        break;
    case 1:
        //FCFS-ECMP
        return FCFS_ECMP();
        break;
    case 2:
        //FCFS-RoundRobin
        return FCFS_RoundRobin();
        break;
    case 3:
        //Non-delayScheduling
        finishedWQEList =  Non_delayScheduling();
        return finishedWQEList;
        break;
    case 4:
        //DirectSchedule
        finishedWQEList =  DirectSchedule();
        return finishedWQEList;
        break;
   case 5:
        //CreditSchedule
        finishedWQEList =  CreditSchedule();
        return finishedWQEList;
        break;
    default:
        //Round-by-Round
        // for(uint32_t round = 0;round<roundMax;round++){
        //     std::vector<Ptr<WQE>> list =  RoundbyRound(round);
        //     for(auto wqe: list){
        //         finishedWQEList.push_back(wqe);
        //     }
        // }
        // return finishedWQEList;
        break;
    }
    return finishedWQEList;
}

    void ScheduleRDMA::Init(std::vector<Ptr<WQE>> WQEs_value, Ptr<NetworkMonitor> network_value, 
        Ptr<UtilityFunction> uf_value, uint32_t roundMax_value, uint32_t C_value){
            WQEs = WQEs_value;
            network = network_value;
            uf = uf_value;
            roundMax = roundMax_value;
            C = C_value;
            Capacity = C_value;
        }
    void ScheduleRDMA::CIncrement(uint32_t incValue){
        C+=incValue;
        Cflag = true;
    }

    void ScheduleRDMA::CDecrement(uint32_t decValue){
        C -=decValue;
    }

    void ScheduleRDMA::updateIdleTime(Ptr<WQE> wqe){
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        Ptr<NetworkPath> path = wqe->targetPath;
        std::string idleKey = path->getIdleKey(wqe->src,dstTorId, path->id);
        // path->idleStartTime[idleKey] = path->idleStartTime[idleKey]+ wqe->realSemiCompletionTime - wqe->completionTime;
        path->idleStartTime[idleKey] = path->idleStartTime[idleKey] - wqe->size;
    }

    // void ScheduleRDMA::updateSeletedPath(uint32_t dst){
    //     std::vector<uint32_t> pathIndexList = selectedPath[dst];
    //     for(auto index : pathIndexList){
            
    //     }
    // }
    void ScheduleRDMA::addArrivedWQE(Ptr<WQE> wqe){
        arrivedWQEs.push_back(wqe);
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        if(arrivedWQEMap.find(dstTorId) == arrivedWQEMap.end()){
            std::multimap<uint32_t,Ptr<WQE>,std::less<uint32_t>> map;
            map.insert(std::make_pair(wqe->size,wqe));
            arrivedWQEMap[dstTorId] = map;
        }else{
            std::multimap<uint32_t,Ptr<WQE>,std::less<uint32_t>>& map = arrivedWQEMap[dstTorId];
            map.insert(std::make_pair(wqe->size,wqe));
        }
    }

    void ScheduleRDMA::deleteArrivedWQE(Ptr<WQE> wqe){
        auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
        arrivedWQEs.erase(it);
        uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
        uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
        assert(arrivedWQEMap.find(dstTorId) != arrivedWQEMap.end());
        std::multimap<uint32_t,Ptr<WQE>,std::less<uint32_t>>& map = arrivedWQEMap[dstTorId];
        auto inner_iter = std::find_if(map.begin(), map.end(), 
        [&wqe](const std::pair<const uint32_t, Ptr<WQE>>& kv) { return kv.second == wqe; });
        assert(inner_iter != map.end());
        if (inner_iter != map.end()) {
            map.erase(inner_iter); // 删除特定元素
        }
    }
}