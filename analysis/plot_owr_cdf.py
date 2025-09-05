import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from cycler import cycler
import math
from collections import defaultdict
import argparse
import subprocess
import os
import sys

C = [
    'xkcd:grass green',
    'xkcd:blue',
    'xkcd:purple',
    'xkcd:orange',
    'xkcd:grey',
    'xkcd:brick red',
    'xkcd:black',
    'xkcd:teal',
    'xkcd:brown'
]

LS = [
    'solid',
    'solid',
    'solid',
    'solid',
    'dashed',
    'dotted',
    'dashdot',
    'dashdot',
    'dashdot'
]

M = [
    'o',
    's',
    'x',
    'v',
    'D',
    'D'
]

H = [
    '//',
    'o',
    '***',
    'x',
    'xxx',
    'xxx'
]
def getFilePath():
    dir_path = os.path.dirname(os.path.realpath(__file__))
    print("File directory: {}".format(dir_path))
    return dir_path

# def plot_cdf(csv_path, output_img="cdf_plot.png"):
#     # 读取CDF数据
#     df = pd.read_csv(csv_path)
#     counts = df['count'].values
#     cdf = df['cdf'].values

#     # 创建图表
#     plt.figure(figsize=(12, 7))

#     # 绘制CDF曲线
#     plt.plot(counts, cdf * 100,  # 转换为百分比
#              linewidth=2.5,
#              color='#1f77b4',
#              marker='o',
#              markersize=4,
#              markerfacecolor='white',
#              markeredgewidth=1.5)

#     # 添加标记点 - 选择关键百分位点
#     percentiles = [0.25, 0.5, 0.75, 0.9, 0.95, 0.99]
#     for p in percentiles:
#         idx = np.searchsorted(cdf, p)
#         if idx < len(counts):
#             plt.plot(counts[idx], cdf[idx] * 100, 'ro')
#             plt.annotate(f'{p * 100:.0f}% (k={counts[idx]})',
#                          (counts[idx], cdf[idx] * 100),
#                          textcoords="offset points",
#                          xytext=(10, -15),
#                          ha='left')

#     # 设置图表元素
#     plt.title('OWR CDF', fontsize=16)
#     plt.xlabel('Number of OWRs', fontsize=12)
#     plt.ylabel('CDF', fontsize=12)
#     plt.grid(True, linestyle='--', alpha=0.7)

#     # 优化坐标轴范围
#     max_k = counts[-1]
#     plt.xlim(-0.5, min(max_k + 2, counts[np.searchsorted(cdf, 0.99)] * 1.5))
#     plt.ylim(0, 101)

#     # 添加辅助线
#     for y in [25, 50, 75, 90, 95, 99]:
#         plt.axhline(y=y, color='gray', linestyle=':', alpha=0.5)

#     # 保存并显示
#     plt.tight_layout()
#     plt.savefig(output_img, dpi=300)
#     plt.show()
#     print(f"CDF图已保存至: {output_img}")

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

def main():

    parser = argparse.ArgumentParser(description='Plotting CDF of OWRs')
    parser.add_argument('-sT', dest='time_limit_begin', action='store', type=int, default=2000000000, help="only consider flows that finish after T, default=2005000000 ns")
    parser.add_argument('-fT', dest='time_limit_end', action='store', type=int, default=2100000000, help="only consider flows that finish before T, default=10000000000 ns")

    args = parser.parse_args()
    time_start = args.time_limit_begin
    time_end = args.time_limit_end

    file_dir = getFilePath()
    output_dir = file_dir + "/../mix/output"
    fig_dir = file_dir + "/figures"
    
    #DQCQN
    # config_id0 = "848549361"
    # config_id1 = "383909457"
    # config_id3 = "306758197"
    # config_id4 = "767117386"
    # load = "80"
    
    #IRN
    # config_id0 = "744837666"
    # config_id1 = "611134206"
    # config_id3 = "775977376"
    # config_id4 = "964233254"
    # load = "80"

    #Timely
    # config_id0 = "187432781"
    config_id0 = "897265638"
    config_id1 = "852415843"
    config_id3 = "24777149"
    config_id4 = "108402022"
    load = "80"

    #HPCC
    # config_id0 = "865569984"
    # config_id1 = "132903161"
    # config_id3 = "620972810"
    # config_id4 = "149665717"
    # load = "80"

    topo = "leaf_spine_128_100G_OS2"
    lb_mode = "ECMP"
    schedule_mode0 = "DelaySched"
    # schedule_mode2 = "RoundRobin"
    schedule_mode1 = "Credit+ECMP"
    schedule_mode3 = "NonDelaySched"
    schedule_mode4 = "Credit+Conga"
    # schedule_mode5 = "Flowlet"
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

    cdf_data0 = output_dir + "/{id}/{id}_out_owr.txt".format(id=config_id0)
    cdf_data1 = output_dir + "/{id}/{id}_out_owr.txt".format(id=config_id1)
    cdf_data3 = output_dir + "/{id}/{id}_out_owr.txt".format(id=config_id3)
    cdf_data4 = output_dir + "/{id}/{id}_out_owr.txt".format(id=config_id4)

    # 读取CDF数据
    df0 = pd.read_csv(cdf_data0)
    counts0 = df0['count'].values
    cdf0 = df0['cdf'].values

    df1 = pd.read_csv(cdf_data1)
    counts1 = df1['count'].values
    cdf1 = df1['cdf'].values

    df3 = pd.read_csv(cdf_data3)
    counts3 = df3['count'].values
    cdf3 = df3['cdf'].values

    df4 = pd.read_csv(cdf_data4)
    counts4 = df4['count'].values
    cdf4 = df4['cdf'].values
    # 创建图表
    fig = plt.figure(figsize=(5, 4))
    ax = fig.add_subplot(111)
    fig.tight_layout()

    ax.set_xlabel("Number of OWRs", fontsize=11.5)
    ax.set_ylabel("CDF", fontsize=11.5)
    ax.spines['top'].set_visible(False)
    ax.spines['right'].set_visible(False)
    ax.yaxis.set_ticks_position('left')
    ax.xaxis.set_ticks_position('bottom')

    # 绘制CDF曲线
    ax.plot(counts0, cdf0 * 100,  # 转换为百分比
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode0))
    ax.plot(counts1, cdf1 * 100,  # 转换为百分比
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode1))
    ax.plot(counts3, cdf3 * 100,  # 转换为百分比
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode3))
    ax.plot(counts4, cdf4 * 100,  # 转换为百分比
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode4))

    ax.legend(bbox_to_anchor=(0.0, 1.2), loc="upper left", borderaxespad=0,
            frameon=False, fontsize=12, facecolor='white', ncol=2,
            labelspacing=0.4, columnspacing=0.8)

    ax.tick_params(axis="x", rotation=40)
    # ax.set_xticks(([0] + counts0)[::2])
    # ax.set_xticklabels(([0] + size2str(counts0)), fontsize=10.5)
    ax.set_ylim(bottom=1)
    # ax.set_yscale("log")

    fig.tight_layout()
    ax.grid(which='minor', alpha=0.2)
    ax.grid(which='major', alpha=0.5)
    fig_filename = fig_dir + "/{}.pdf".format("P99_TOPO_{}_LOAD_{}_OWR_{}".format(topo, load, config_id0))
    print(fig_filename)
    plt.savefig(fig_filename, transparent=False, bbox_inches='tight')
    plt.close()
# 使用示例
if __name__ == "__main__":
    setup()
    main()
