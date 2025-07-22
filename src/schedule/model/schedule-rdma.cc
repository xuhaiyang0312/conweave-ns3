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
    ScheduleRDMA::ScheduleRDMA() : WQEs(),network(), uf(), roundMax(10), C(5), Cflag(true), curRound(0){}
    // ScheduleRDMA::ScheduleRDMA() {
    //     network = CreateObject<NetworkMonitor>();
    //     uf = CreateObject<UtilityFunction>();
    // }
    

uint32_t getIdleStartTime(Ptr<WQE> wqe, Ptr<NetworkPath> path){
    std::string idleKey = path->getIdleKey(wqe->src,wqe->dst,path->id);
    if(path->idleStartTime.find(idleKey) == path->idleStartTime.end()){
        return 0;
    }else{
        return path->idleStartTime[idleKey];
    }
}
std::vector<Ptr<WQE>> ScheduleRDMA::schedule()
{
    // cout<<"Schedule node "<<node->GetId()<<"\n";
    bool newWQE = false;
    std::vector<Ptr<WQE>> finishedWQEList;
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
    if(!newWQE && !Cflag){
        // cout<<"没有任务到达，资源回收，返回空\n";
        return finishedWQEList;
    }
    Cflag = false;
    if(arrivedWQEs.empty()){
        //没有任务到达，返回空集合
        return finishedWQEList;
    }
    if(C == 0){
        //没有资源，返回空集合
        return finishedWQEList;
    }
    vector<Ptr<WQE>> curWQEList = arrivedWQEs;
    std::map<std::string,uint32_t> carryTimeMap;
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
    uint32_t realPkySize = Settings::packet_payload + 14;
    for(uint32_t i = 0; i <arrivedWQEs.size(); i++){
        Ptr<WQE> wqe = arrivedWQEs[i];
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
        uint32_t pktType = wqe->pg;//数据报
        // if(wqe->id == 1476){
        //     std::cout<<"123\n";
        // }
        uint32_t pktSize = ceil((wqe->size+0.0)/Settings::packet_payload);

        if(srcTorId == dstTorId){
            double torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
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
            for(auto &pair : pathList){
                uint32_t latency = 0;
                Ptr<NetworkPath> path = pair.second;
                if(!path->isValiable()){
                    continue;
                }
                uint32_t pathId = path->id;
                std::vector<double> bwVec;
                Ptr<SwitchNode> curNode = srcTorNode;
                
                for(uint32_t k = 0 ;k<5;k++){
                    if(curNode->GetId() == dstTorNode->GetId()){
                        //获取目的地和其Tor之间的带宽
                        // double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000;
                        // bwVec.push_back(dstTorRate);
                        // double realBWPkt = nextNode->GetPktRate(pktType, pktSize);
                        // if(realBWPkt>0 ){
                            // bwVec.push_back(realBWPkt);
                        // }
                        uint32_t latt = curNode->GetPktDelay(pktType, pktSize);
                        latency+=latt;
                        break;
                    }
                    // double realBWPkt = curNode->GetPktRate(pktType, pktSize);
                    // if(realBWPkt>0 ){
                        // bwVec.push_back(realBWPkt);
                    // }
                    uint32_t lat = curNode->GetPktDelay(pktType, pktSize);
                    latency+=lat;
                    //获取每个路径的实时速率
                    uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
                    Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
                    Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                    
                    bwVec.push_back(dev->GetDataRate().GetBitRate()/ 1000000000);//每条链路的带宽 bit / ns
                    
                    Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
                    if(devChannel == dev ){
                        devChannel =   channel->GetDevice(1);
                    }
                    Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
                    // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
                    curNode = nextNode;

                }

                // Ptr<NetworkPath> path = pair.second;
                if(srcTorId == dstTorId){
                    path->velocity = UINT32_MAX;
                }
                // double v = path->velocity;

                double torRate = srcTorNode->GetTorRate(wqe->src,wqe->size); //bit/ns
                // v = min(v,torRate);
                // //两个host节点和tor之间的带宽算进去
                // v = min(v,min(hostTorRate,dstTorRate));
                // uint32_t carryTime = std::ceil(double(wqe->size * 8) / v) ;
                uint32_t carryTime = std::ceil(double(wqe->size * 8) / torRate);
                for(auto velocity : bwVec){
                    carryTime += (std::ceil(double(realPkySize * 8) / velocity));
                }
                carryTime += (std::ceil(double(realPkySize * 8) / hostTorRate));
                carryTime += (std::ceil(double(realPkySize * 8) / dstTorRate));
                carryTime += (path->delay ) * (path->hopNum + 2);
                carryTime+=latency;
                uint32_t idleTime = getIdleStartTime(wqe,path);
                uint32_t st = std::max(idleTime,wqe->arrivalTime);
                st = std::max(uint32_t(Simulator::Now().GetTimeStep()), st);
                // uint32_t ct = st + carryTime;
                uint32_t ct = st + carryTime;
                
                std::string carryTimeKey = std::to_string(wqe->src)+","+std::to_string(wqe->dst)+","+std::to_string(pathId);
                carryTimeMap[carryTimeKey] = carryTime;
                // if(carryTime<carryTime_min){
                //     carryTime_min = carryTime;
                // }
                double f = uf->compute(wqe->weight,wqe->deadLine,ct) / carryTime;
                if(f_max<f){
                    f_max = f;
                }
            }

        }
    }
    double lambda = std::max(1 +f_max,2.0);
    //计算A_3的approximation rate   gamma = 2 log lambda
    double gamma  = 2 * log(lambda);
    //计算IntervalNum = \alpha = \lfloor \frac{\log f(J) - \log f_{min}}{\log \lambda - \log (\lambda -1 )} \rfloor +1 
    uint32_t intervalNum = floor( (log(f_J) - log (f_min)) / (log(gamma) - log(gamma -1))) + 1;
    cout<<Simulator::Now()<<" f_J = "<<f_J << "  f_min = "<<f_min<<" lambda ="<<lambda <<"\n";
    // std::vector<std::vector<Ptr<WQE>>> buckets = ScheduleUtils::splitWQE(arrivedWQEs,roundMax);
    
    uint32_t C_count = 0; //同一个round里的wqe共享一个price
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
    double price = pow(lambda, double(Capacity - C) / double(Capacity));
    cout<<Simulator::Now()<<": Round "<<curRound<<" price = pow("<< lambda <<","<<Capacity - C<<" / "<<Capacity <<") = "<<price<< " Scheduled_WQE_num = "<<network->totalWQENum<<"\n";
    uint32_t timeSlot_max = Simulator::Now().GetNanoSeconds()+(intervalNum) * pow(2,curRound)*1000; //微秒级调度
    for(uint32_t k = 0; k <curWQEList.size(); k++){
        // cout<<" ===== WQE "<<curWQEList[k]->id<<" / "<<intervalNum<<" ===== \n";
        // curWQEList[k]->print();
        double mu_max = 0.0;
        // if(network->totalWQENum >=C){
        //     break;
        // }
        Ptr<NetworkPath> path_target;
        Ptr<WQE> wqe = curWQEList[k];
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
            uint32_t robinIndex = network->robinMap[key];
            uint32_t targetIndex = 0;
            std::vector<Ptr<NetworkPath>> pathList = network->pathListMap[key];

            //获取目的地和其Tor之间的带宽
            // double hostTorRate = DynamicCast<QbbNetDevice>(node->GetDevice(1))->GetDataRate().GetBitRate() / 1000000000;
            // Ptr<Node> dstNode = nodeMap[wqe->dst];
            // double dstTorRate = DynamicCast<QbbNetDevice>(dstNode->GetDevice(1))->GetDataRate().GetBitRate() / 1000000000;
            for(uint32_t index = 0; index< pathList.size(); index++){
                Ptr<NetworkPath> path = pathList[(index + robinIndex)% pathList.size()];
                if(!path->isValiable()){
                    continue;
                }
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
                std::string carryTimeKey = std::to_string(wqe->src)+","+std::to_string(wqe->dst)+","+std::to_string(path->id);
                uint32_t carryTime = carryTimeMap[carryTimeKey];
                uint32_t idleTime = getIdleStartTime(wqe,path);
                // uint32_t st = std::max(idleTime,wqe->arrivalTime);
                uint32_t st = Simulator::Now().GetTimeStep();
                // st = std::max(uint32_t(Simulator::Now().GetTimeStep()), st);
                // uint32_t ct = st + carryTime + (path->delay + wqe->size * 8/100) * path->hopNum ;
                // uint32_t ct = st + carryTime ;
                uint32_t ct = std::max(idleTime,st) + carryTime ;
                
                if(ct>timeSlot_max){
                    continue;
                }
                double cost = carryTime * price ; //微秒计算 
                double ufv = uf->compute(wqe->weight,wqe->deadLine,ct);
                double mu = ufv - cost;
                if(mu >0){
                    if( mu > mu_max){
                        mu_max = mu;
                        path_target = path;
                        ct_target = ct;
                        st_target = st;
                        targetIndex = index;
                    }
                }
            }
            if(mu_max >0 ){
                //更新idleStartTime和totalWQENum
                // wqe->print();
                cout<<" total_WQE_num = "<<network->totalWQENum<<" path_target = "<<path_target->id<<" ct_target = "<<ct_target<<"\n";
                // path_target->idleStartTime = ct_target;
                std::string idleKey = path_target->getIdleKey(wqe->src,wqe->dst,path_target->id);
                path_target->idleStartTime[idleKey] = ct_target;
                network->robinMap[key] = targetIndex+1;
                network->totalWQENum ++;
                finishedWQEList.push_back(wqe);
                wqe->startTime = st_target;
                wqe->completionTime = ct_target;
                wqe->targetPath = path_target;
                C_count++;
                if(C<=C_count){
                    break;
                }
                path_target->increaseLoad();
            }
        }
    }
    // }
    CDecrement(C_count);
    curRound = (curRound+1)%roundMax;
    std::sort(finishedWQEList.begin(), finishedWQEList.end(),
        [](const Ptr<WQE>& a, const Ptr<WQE>& b) {
            return a->startTime < b->startTime; // 按 startTime 升序
        }
    );
    for(auto wqe : finishedWQEList){
        auto it = remove(arrivedWQEs.begin(), arrivedWQEs.end(), wqe); 
        arrivedWQEs.erase(it); //下次不会再调度到这个任务
        finishedWQEs.push_back(wqe);
        wqe->state = 1;
    }
        //输出结果
        //   printWQEs(finishedWQEList);
        return(finishedWQEList);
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
}