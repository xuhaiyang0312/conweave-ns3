import pandas as pd
from collections import defaultdict
import subprocess
import os
import sys
import argparse
import matplotlib as mpl
import matplotlib.pyplot as plt
import matplotlib.ticker as tick
import math
from cycler import cycler

def calculate_pfc_stats(file_path):
    # 读取数据文件（假设无列名）
    df = pd.read_csv(file_path, header=None, delim_whitespace=True, 
                     names=['timestamp', 'node_id', 'node_type', 'device_id', 'pfc_type'])
    
    # 按时间戳排序确保事件顺序正确
    df.sort_values('timestamp', inplace=True)
    
    # 存储未完成的PFC事件和统计结果
    active_events = defaultdict(dict)
    pfc_durations = []
    total_duration = 0
    
    # 遍历每一行事件数据
    for _, row in df.iterrows():
        # 创建唯一事件标识符（节点+设备）
        event_key = (row['node_id'], row['node_type'], row['device_id'])
        
        if row['pfc_type'] == 1:  # PFC开始事件
            if event_key not in active_events:  # 避免覆盖未结束事件
                active_events[event_key]['start'] = row['timestamp']
        else:  # PFC结束事件（type=0）
            if event_key in active_events and 'start' in active_events[event_key]:
                start_time = active_events[event_key]['start']
                duration = row['timestamp'] - start_time
                
                # 记录有效事件
                pfc_durations.append({
                    'node_id': row['node_id'],
                    'node_type': row['node_type'],
                    'device_id': row['device_id'],
                    'start_time': start_time,
                    'end_time': row['timestamp'],
                    'duration': duration
                })
                total_duration += duration
                del active_events[event_key]  # 移除已完成事件
    
    # 统计结果
    total_count = len(pfc_durations)
    avg_duration = total_duration / total_count if total_count > 0 else 0
    
    return {
        'total_count': total_count,
        'total_duration': total_duration,
        'avg_duration': avg_duration,
        'event_details': pfc_durations
    }

def getFilePath():
    dir_path = os.path.dirname(os.path.realpath(__file__))
    print("File directory: {}".format(dir_path))
    return dir_path
	
# 使用示例
if __name__ == "__main__":
	
	# file_dir = "/home/seu/repos/ns-3/ns-allinone-3.19/ns-3.19"
    # fig_dir = file_dir + "/figures"
    output_dir = "/home/seu/repos/ns-3/ns-allinone-3.19/ns-3.19/mix/output"

	#60
    config_id2 = "268566960"
    # config_id0 = "899292440"
    config_id0 = "681214"
    load = "60"

    pfc_slowdown0 = output_dir + "/{id}/{id}_out_pfc.txt".format(id=config_id0)
    result0 = calculate_pfc_stats(pfc_slowdown0)
    
    print(f"PFC事件总次数: {result0['total_count']}")
    print(f"PFC总持续时间: {result0['total_duration']} (时间单位)")
    print(f"平均持续时间: {result0['avg_duration']:.2f} (时间单位)")
    
    # 输出前5个事件的详情（调试用）
    print("\n前5个事件详情:")
    for i, event in enumerate(result0['event_details'][:5]):
        print(f"事件{i+1}: 节点{event['node_id']}-设备{event['device_id']} | "
              f"持续时间: {event['duration']} | "
              f"起止: {event['start_time']}→{event['end_time']}")