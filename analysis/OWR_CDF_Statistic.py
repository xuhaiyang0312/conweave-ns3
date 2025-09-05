import pandas as pd
import numpy as np
from collections import defaultdict
import argparse
import subprocess
import os
import sys

def calculate_cdf(file_path,time_start,time_end):
    # 读取数据文件（假设制表符分隔）
    df = pd.read_csv(file_path, sep='\s+', usecols=['realStartTime', 'realFullCompletionTime'])

    # 创建事件列表：开始事件(+1)和结束事件(-1)
    events = []
    for _, row in df.iterrows():
        events.append((row['realStartTime'], 1))
        events.append((row['realFullCompletionTime'], -1))

    # 按时间排序事件（相同时间时结束事件优先）
    events.sort(key=lambda x: (x[0], x[1]))

    # 初始化统计变量
    current_count = 0
    prev_time = events[0][0]
    count_duration = defaultdict(int)

    # 处理所有事件
    for time, delta in events:
        if time >= time_start and time <= time_end:
            # 计算当前计数持续时间
            duration = time - prev_time
            if duration > 0 and current_count >= 0:
                count_duration[current_count] += duration

            # 更新计数和时间
            current_count += delta
            prev_time = time

    # 计算总时间
    total_duration = sum(count_duration.values())

    # 准备CDF数据
    max_count = max(count_duration.keys())
    cdf_data = []
    cumulative_time = 0

    # 遍历所有可能的计数值（0到最大值）
    for count in range(0, max_count + 1):
        if count in count_duration:
            cumulative_time += count_duration[count]
        cdf = cumulative_time / total_duration
        cdf_data.append((count, cdf))

    return np.array(cdf_data), total_duration

def getFilePath():
    dir_path = os.path.dirname(os.path.realpath(__file__))
    print("File directory: {}".format(dir_path))
    return dir_path

# 使用示例
if __name__ == "__main__":
    parser = argparse.ArgumentParser(description='Plotting CDF of OWRs')
    parser.add_argument('-sT', dest='time_limit_begin', action='store', type=int, default=2000000000, help="only consider flows that finish after T, default=2005000000 ns")
    parser.add_argument('-fT', dest='time_limit_end', action='store', type=int, default=2100000000, help="only consider flows that finish before T, default=10000000000 ns")
    parser.add_argument('-id', dest='config_id', action='store', type=int, default=2100000000, help="only consider flows that finish before T, default=10000000000 ns")

    args = parser.parse_args()
    time_start = args.time_limit_begin
    time_end = args.time_limit_end

    file_dir = getFilePath()
    output_dir = file_dir + "/../mix/output"

    config_id_set = {"897265638","808965749"}
    # config_id_set = {"383909457","767117386","306758197","848549361","899407865","744837666","611134206","775977376"
    # ,"964233254","865569984","865569984","132903161","620972810","149665717","149665717"
    # ,"187432781","852415843","24777149","108402022"}
    # config_id0 = "383909457"
    # config_id0 = "767117386"
    # config_id0 = "306758197"
    # config_id0 = "848549361"
    # config_id0 = "899407865"
    # config_id0 = "744837666"
    # config_id0 = "611134206"
    # config_id0 = "775977376"
    # config_id0 = "964233254"
    # config_id0 = "865569984"
    # config_id0 = "132903161"
    # config_id0 = "620972810"
    # config_id0 = "149665717"
    # config_id0 = "187432781"
    # config_id0 = "852415843"
    # config_id0 = "24777149"
    # config_id0 = "108402022"

    for config_id0 in config_id_set:
        # ploting
        cdf_0 = output_dir + "/{id}/{id}_wqe_out.txt".format(id=config_id0)
        cdf_data, total_duration = calculate_cdf(cdf_0,time_start,time_end)
        output_file = output_dir + "/{id}/{id}_out_owr.txt".format(id=config_id0)
        # 保存结果
        pd.DataFrame(cdf_data, columns=['count', 'cdf']).to_csv(output_file, index=False)
        print(f"处理完成! 总时间跨度: {total_duration}, 已保存结果到"+output_file)