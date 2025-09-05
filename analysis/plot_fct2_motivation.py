#!/usr/bin/python3

import subprocess
import os
import sys
import argparse
import matplotlib as mpl
import matplotlib.pyplot as plt
import matplotlib.ticker as tick
import math
import numpy as np
from cycler import cycler



# LB/CC mode matching
cc_modes = {
    1: "dcqcn",
    2: "pcn",
    3: "hp",
    7: "timely",
    8: "dctcp",
    
}
lb_modes = {
    0: "fecmp",
    2: "drill",
    3: "conga",
    6: "letflow",
    9: "conweave",
}
schedule_modes = {
    0: "Round-by-Round",
    1: "FCFS-ECMP",
    2: "RoundRobin",
}
topo2bdp = {
    "topology_40G_OS2": 153000,
    "leaf_spine_128_100G_OS2": 104000,  # 2-tier
    "motivation_topology": 104000,
    "fat_k4_100G_OS2": 153000, # 3-tier -> core 400G
}

C = [
    'xkcd:grass green',
    'xkcd:blue',
    'xkcd:purple',
    'xkcd:orange',
    'xkcd:teal',
    'xkcd:brick red',
    'xkcd:black',
    'xkcd:brown',
    'xkcd:grey',
]

LS = [
    'solid',
    'dashed',
    'dotted',
    'dashdot'
]

M = [
    'o',
    's',
    'x',
    'v',
    'D'
]

H = [
    '//',
    'o',
    '***',
    'x',
    'xxx',
]

def setup():
    """Called before every plot_ function"""

    def lcm(a, b):
        return abs(a*b) // math.gcd(a, b)

    def a(c1, c2):
        """Add cyclers with lcm."""
        l = lcm(len(c1), len(c2))
        c1 = c1 * (l//len(c1))
        c2 = c2 * (l//len(c2))
        return c1 + c2

    def add(*cyclers):
        s = None
        for c in cyclers:
            if s is None:
                s = c
            else:
                s = a(s, c)
        return s

    plt.rc('axes', prop_cycle=(add(cycler(color=C),
                                   cycler(linestyle=LS),
                                   cycler(marker=M))))
    plt.rc('lines', markersize=5)
    plt.rc('legend', handlelength=3, handleheight=1.5, labelspacing=0.25)
    plt.rcParams["font.family"] = "sans"
    plt.rcParams["font.size"] = 10
    plt.rcParams['pdf.fonttype'] = 42
    plt.rcParams['ps.fonttype'] = 42


def getFilePath():
    dir_path = os.path.dirname(os.path.realpath(__file__))
    print("File directory: {}".format(dir_path))
    return dir_path

def get_pctl(a, p):
	i = int(len(a) * p)
	return a[i]

def size2str(steps):
    result = []
    for step in steps:
        if step < 10000:
            result.append("{:.1f}K".format(step / 1000))
        elif step < 1000000:
            result.append("{:.0f}K".format(step / 1000))
        else:
            result.append("{:.1f}M".format(step / 1000000))

    return result


def get_steps_from_raw(filename, time_start, time_end, step=5):
    # time_start = int(2.005 * 1000000000)
    # time_end = int(3.0 * 1000000000) 
    cmd_slowdown = "cat %s"%(filename)+" | awk '{ if ($6>"+"%d"%time_start+" && $6+$7<"+"%d"%(time_end)+") { slow=$7/$8; print slow<1?1:slow, $5} }' | sort -n -k 2"    
    # cmd_slowdown = "cat %s"%(filename)+" | awk '{ if ($6>"+"%d"%time_start+" && $6+$7<"+"%d"%(time_end)+") { slow=$7; print slow<1?1:slow, $5} }' | sort -n -k 2"    
    output_slowdown = subprocess.check_output(cmd_slowdown, shell=True)
    aa = output_slowdown.decode("utf-8").split('\n')[:-2]
    nn = len(aa)
    print(aa)
    print(nn)
    res = []
    for item in aa:
        res.append(float(item.split(' ')[0]))
    print(res)
    return res

def main():
    parser = argparse.ArgumentParser(description='Plotting FCT of results')
    parser.add_argument('-sT', dest='time_limit_begin', action='store', type=int, default=2000000000, help="only consider flows that finish after T, default=2005000000 ns")
    parser.add_argument('-fT', dest='time_limit_end', action='store', type=int, default=10000000000, help="only consider flows that finish before T, default=10000000000 ns")
    
    args = parser.parse_args()
    time_start = args.time_limit_begin
    time_end = args.time_limit_end
    STEP = 5 # 5% step

    file_dir = getFilePath()
    fig_dir = file_dir + "/figures"
    output_dir = file_dir + "/../mix/output"

    # read history file
    map_key_to_id = dict()
    #80
    # config_id0 = "309882029"
    # config_id1 = "892609798"
    # config_id0 = "455391733"
    # config_id1 = "932819302"
    config_id0 = "801206582"
    config_id1 = "538519897"

    load = "40"
    topo = "motivation_topology"
    lb_mode = "ECMP"
    schedule_mode0 = "RoundbyRound"
    schedule_mode1 = "FCFS-ECMP"
    ################## AVG plotting ##################
    fig = plt.figure(figsize=(5, 4))
    ax = fig.add_subplot(111)
    fig.tight_layout()

    ax.set_xlabel("Flow Size (Bytes)", fontsize=11.5)
    ax.set_ylabel("Avg FCT Slowdown", fontsize=11.5)

    ax.spines['top'].set_visible(False)
    ax.spines['right'].set_visible(False)
    ax.yaxis.set_ticks_position('left')
    ax.xaxis.set_ticks_position('bottom')

    xvals = [i for i in range(STEP, 100 + STEP, STEP)]

    # plotting
    # fct_slowdown0 = output_dir + "/{id}/{id}_out_fct_Round12.txt".format(id=config_id0)
    fct_slowdown0 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id0)
    result0 = get_steps_from_raw(fct_slowdown0, int(time_start), int(time_end), STEP)
    fct_slowdown1 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id1)
    result1 = get_steps_from_raw(fct_slowdown1, int(time_start), int(time_end), STEP)
    print(sum(result0)/len(result0))
    print(sum(result1)/len(result1))


    # 创建图形
    fig, ax = plt.subplots(figsize=(8, 5))

    groups = ['90us', '100us']  # x 轴分组标签

    # 设置参数
    bar_width = 0.35  # 条形宽度
    x = np.arange(len(groups))  # 分组中心位置：[0, 1]

    # 绘制两组数据的条形图
    rects0 = ax.bar(x - bar_width/2, sum(result0)/len(result0), bar_width, label='Path1', color='skyblue', edgecolor='black')
    rects1 = ax.bar(x + bar_width/2, sum(result1)/len(result1), label='Path2', color='salmon', edgecolor='black')

    # 添加数值标签（显示在每个条形顶部）
    def add_labels(rects):
        for rect in rects:
            height = rect.get_height()
            ax.annotate(f'{height}',
                        xy=(rect.get_x() + rect.get_width() / 2, height),
                        xytext=(0, 3),  # 垂直偏移
                        textcoords="offset points",
                        ha='center', va='bottom')

    add_labels(rects0)
    add_labels(rects1)

    # 设置图表属性
    ax.set_xlabel('Schedule Time')  # x 轴标签
    ax.set_ylabel('FCT')  # y 轴标签
    ax.set_title('Grouped Bar Chart: res0 vs res1')  # 标题
    ax.set_xticks(x)  # x 轴刻度位置
    ax.set_xticklabels(groups)  # x 轴刻度标签
    ax.legend()  # 显示图例
    ax.grid(axis='y', linestyle='--', alpha=0.7)  # 添加横向网格线

    # 自动调整布局并显示
    plt.tight_layout()
    plt.show()

    fig_filename = fig_dir + "/{}.pdf".format("1AVG_TOPO_{}_LOAD_{}_FC_{}".format(topo, load, config_id0))
    print(fig_filename)
    plt.savefig(fig_filename, transparent=False, bbox_inches='tight')
    plt.close()

if __name__=="__main__":
    setup()
    main()
