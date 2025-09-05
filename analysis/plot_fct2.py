#!/usr/bin/python3

import subprocess
import os
import sys
import argparse
import matplotlib as mpl
import matplotlib.pyplot as plt
import matplotlib.ticker as tick
import math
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
    0: "DelayScheduling",
    1: "ECMP",
    2: "RoundRobin",
    3: "Non-delayScheduling",
    4: "Conga",
    5: "Flowlet"
}
topo2bdp = {
    "topology_40G_OS2": 153000,
    "leaf_spine_128_100G_OS2": 104000,  # 2-tier
    "fat_k4_100G_OS2": 153000, # 3-tier -> core 400G
}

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
    output_slowdown = subprocess.check_output(cmd_slowdown, shell=True)
    aa = output_slowdown.decode("utf-8").split('\n')[:-2]
    nn = len(aa)
    # CDF of FCT
    res = [[i/100.] for i in range(0, 100, step)]
    for i in range(0,100,step):
        l = int(i * nn / 100)
        r = int((i+step) * nn / 100)
        fct_size = aa[l:r]
        fct_size = [[float(x.split(" ")[0]), int(x.split(" ")[1])] for x in fct_size]
        fct = sorted(map(lambda x: x[0], fct_size))
        res[int(i/step)].append(fct_size[-1][1]) # flow size
        
        res[int(i/step)].append(sum(fct) / len(fct)) # avg fct
        res[int(i/step)].append(get_pctl(fct, 0.5)) # mid fct
        res[int(i/step)].append(get_pctl(fct, 0.95)) # 95-pct fct
        res[int(i/step)].append(get_pctl(fct, 0.99)) # 99-pct fct
        res[int(i/step)].append(get_pctl(fct, 0.999)) # 99-pct fct
    
    # ## DEBUGING ###
    # print("{:5} {:10} {:5} {:5} {:5} {:5} {:5}  <<scale: {}>>".format("CDF", "Size", "Avg", "50%", "95%", "99%", "99.9%", "us-scale"))
    # for item in res:
    #     line = "%.3f %3d"%(item[0] + step/100.0, item[1])
    #     i = 1
    #     line += "\t{:.3f} {:.3f} {:.3f} {:.3f} {:.3f}".format(item[i+1], item[i+2], item[i+3], item[i+4], item[i+5])
    #     print(line)

    result = {"avg": [], "p99": [], "size": []}
    for item in res:
        result["avg"].append(item[2])
        result["p99"].append(item[5])
        result["size"].append(item[1])

    return result

def main():
    parser = argparse.ArgumentParser(description='Plotting FCT of results')
    parser.add_argument('-sT', dest='time_limit_begin', action='store', type=int, default=2000000000, help="only consider flows that finish after T, default=2005000000 ns")
    parser.add_argument('-fT', dest='time_limit_end', action='store', type=int, default=2090000000, help="only consider flows that finish before T, default=10000000000 ns")
    
    args = parser.parse_args()
    time_start = args.time_limit_begin
    time_end = args.time_limit_end
    STEP = 5 # 5% step

    file_dir = getFilePath()
    fig_dir = file_dir + "/figures"
    output_dir = file_dir + "/../mix/output"
    # output_dir = ""
    history_filename = file_dir + "/../mix/.history"

    # read history file
    map_key_to_id = dict()

    # test_n = 10
    # with open(history_filename, "r") as f:
    #     for line in f.readlines():
    #         for topo in topo2bdp.keys():
    #             if topo in line:
    #                 parsed_line = line.replace("\n", "").split(',')
    #                 config_id = parsed_line[1]
    #                 cc_mode = cc_modes[int(parsed_line[2])]
    #                 lb_mode = lb_modes[int(parsed_line[3])]
    #                 encoded_fc = (int(parsed_line[9]), int(parsed_line[10]))
    #                 if encoded_fc == (0, 1):
    #                     flow_control = "IRN"
    #                 elif encoded_fc == (1, 0):
    #                     flow_control = "Lossless"
    #                 else:
    #                     continue
    #                 topo = parsed_line[13]
    #                 netload = parsed_line[16]
    #                 key = (topo, netload, flow_control)
    #                 if key not in map_key_to_id:
    #                     map_key_to_id[key] = [[config_id, lb_mode]]
    #                 else:
    #                     map_key_to_id[key].append([config_id, lb_mode])
    #
    # for k, v in map_key_to_id.items():
    
    #40
    # config_id2 = "224416977"
    # config_id2 = "268566960"

    # config_id0 = "773276755"
    # config_id0 = "499401933"
    # config_id0 = "333047737"
    # config_id1 = "311124300"

    # config_id2 = "567969850"
    # # config_id0 = "968925153"
    # config_id0 = "14177083"
    # config_id1 = "690245695"

    # # config_id0 = "383161929"
    # # config_id0 = "569255008"
    # # config_id0 = "123"
    # # config_id0 = "747347533"
    # # config_id0 = "383738926"
    # # config_id0 = "273782545"
    # # config_id0 = "910476676"
    # # config_id0 = "818714583"
    # # config_id0 = "792424270"
    # # config_id0 = "900786230"
    # config_id0 = "89309703"
    # config_id1 = "558341662"
    # # config_id2 = "198155357"
    # config_id2 = "198155357"
    # config_id3 = "51759199"
    # config_id4 = "764119928"
    # load = "40"


    # #60
    # config_id2 = "268566960"
    # # config_id0 = "899292440"
    # config_id0 = "681214"
    # config_id1 = "639454082"

    # config_id2 = "722361493"
    # # config_id0 = "916957058"
    # # config_id0 = "908517579"
    # # config_id0 = "283557822"
    # config_id0 = "897925628"
    # config_id1 = "258222629"

    # # config_id2 = "780416359"
    # # config_id0 = "944613141"
    # # config_id1 = "526699582"
    # # config_id2 = "780416359"
    # config_id2 = "941432007"
    # # config_id2 = "829232068"
    # # config_id0 = "997912822"
    # # config_id0 = "121651368"
    # config_id0 = "759095893"
    # # config_id0 = "681218528"
    # config_id1 = "526699582"
    # config_id3 = "175760185"
    # config_id4 = "941432007"
    # load = "60"

    #80
    # # config_id2 = "699868180"
    # # config_id2 = "492701832"
    # config_id2 = "902270774"
    # # config_id0 = "890890284"
    # # config_id0 = "171215436"
    # config_id0 = "911207543"
    # # config_id0 = "200609081"
    # # config_id1 = "52532799"
    # # config_id1 = "973120658"
    # config_id1 = "134526251"

    # # config_id0 = "886363" 
    # # config_id0 = "275194329"
    # # config_id0 = "554286401"
    # config_id0 = "848549361"
    # config_id1 = "383909457"
    # config_id2 = "902270774"
    # config_id3 = "306758197"
    # # config_id4 = "573999279"
    # # config_id4 = "782069836"
    # # config_id4 = "899407865"
    # config_id4 = "767117386"
    # config_id5 = "455900717"
    # load = "80"

    #IRN
    #60
    # config_id2 = "773520612"
    # config_id0 = "638175388"
    # config_id1 = "987814755"

    # config_id2 = "200347495"
    # # config_id0 = "416820831"
    # config_id0 = "963699441"
    # # config_id0 = "273428175"
    # config_id1 = "160802108"
    # config_id3 = "999206114"
    # load = "60"

    #IRN
    #80
    # config_id2 = "415281213"
    # config_id0 = "803973614"
    # config_id1 = "975024979"
    config_id2 = "505155384"
    # config_id0 = "721268190"
    # config_id0 = "341413202"
    config_id0 = "744837666"
    # config_id1 = "727231176"
    config_id1 = "611134206"
    config_id3 = "176863282"
    # config_id4 = "505155384"
    config_id4 = "964233254"
    config_id5 = "260442285"
    load = "80"
    

    #HPCC
    #20
    # config_id2 = "223850907"
    # config_id0 = "361379254"
    # config_id1 = "223850907"
    # config_id3 = "223850907"
    # load = "20"

    #40
    # config_id2 = "434441701"
    # config_id0 = "6968186"
    # config_id1 = "161192059"
    # config_id3 = "719789943"
    # load = "40"

    #60
    # config_id2 = "404359101"
    # config_id0 = "565178509"
    # config_id1 = "331311281"
    # config_id3 = "353023102"
    # load = "60"

    #80
    # config_id2 = "323152636"
    # config_id0 = "416900025"
    # # config_id0 = "865569984"
    # # config_id1 = "444989585"
    # config_id1 = "132903161"
    # config_id3 = "839275624"
    # # config_id4 = "827430418"
    # config_id4 = "149665717"
    # load = "80"


    #Timely
    #80
    # config_id2 = "271262482"
    # # config_id0 = "808965749"
    # config_id0 = "897265638"
    # # config_id1 = "723488375"
    # config_id1 = "852415843"
    # config_id3 = "467594178"
    # # config_id3 = "24777149"
    # # config_id4 = "959557304"
    # config_id4 = "108402022"
    # load = "80"

    # mu<0
    # config_id2 = "283557822"
    # # config_id0 = "916957058"
    # # config_id0 = "908517579"
    # config_id0 = "479803926"
    # config_id1 = "283557822"
    # load = "60"


    # dif b
    # config_id2 = "873700440"
    # config_id0 = "200609081"
    # config_id1 = "890890284"
    # load = "80"

    topo = "leaf_spine_128_100G_OS2"
    lb_mode = "ECMP"
    schedule_mode0 = "DelayScheduling"
    # schedule_mode2 = "RoundRobin"
    schedule_mode1 = "ECMP"
    schedule_mode3 = "Non-delayScheduling"
    schedule_mode4 = "Conga"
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

    xvals = [i for i in range(STEP, 100 + STEP, STEP)]

    # plotting
    # fct_slowdown0 = output_dir + "/{id}/{id}_out_fct_Round12.txt".format(id=config_id0)
    fct_slowdown0 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id0)
    result0 = get_steps_from_raw(fct_slowdown0, int(time_start), int(time_end), STEP)
    # fct_slowdown2 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id2)
    # result2 = get_steps_from_raw(fct_slowdown2, int(time_start), int(time_end), STEP)
    fct_slowdown1 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id1)
    result1 = get_steps_from_raw(fct_slowdown1, int(time_start), int(time_end), STEP)
    fct_slowdown3 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id3)
    result3 = get_steps_from_raw(fct_slowdown3, int(time_start), int(time_end), STEP)
    fct_slowdown4 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id4)
    result4 = get_steps_from_raw(fct_slowdown4, int(time_start), int(time_end), STEP)
    # fct_slowdown5 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id5)
    # result5 = get_steps_from_raw(fct_slowdown5, int(time_start), int(time_end), STEP)

    ax.plot(xvals,
            result0["avg"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode0))

    # ax.plot(xvals,
            # result2["avg"],
            # markersize=1.0,
            # linewidth=3.0,
            # label="{}".format(schedule_mode2))

    ax.plot(xvals,
            result1["avg"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode1))
    ax.plot(xvals,
            result3["avg"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode3))
    ax.plot(xvals,
            result4["avg"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode4))
    # ax.plot(xvals,
            # result5["avg"],
            # markersize=1.0,
            # linewidth=3.0,
            # label="{}".format(schedule_mode5))

    ax.legend(bbox_to_anchor=(0.0, 1.2), loc="upper left", borderaxespad=0,
            frameon=False, fontsize=12, facecolor='white', ncol=2,
            labelspacing=0.4, columnspacing=0.8)

    ax.tick_params(axis="x", rotation=40)
    ax.set_xticks(([0] + xvals)[::2])
    ax.set_xticklabels(([0] + size2str(result0["size"]))[::2], fontsize=10.5)
    ax.set_ylim(bottom=1)
    # ax.set_yscale("log")

    fig.tight_layout()
    ax.grid(which='minor', alpha=0.2)
    ax.grid(which='major', alpha=0.5)
    fig_filename = fig_dir + "/{}.pdf".format("AVG_TOPO_{}_LOAD_{}_FC_{}".format(topo, load, config_id0))
    print(fig_filename)
    plt.savefig(fig_filename, transparent=False, bbox_inches='tight')
    plt.close()




    ################## P99 plotting ##################
    fig = plt.figure(figsize=(5, 4))
    ax = fig.add_subplot(111)
    fig.tight_layout()

    ax.set_xlabel("Flow Size (Bytes)", fontsize=11.5)
    ax.set_ylabel("p99 FCT Slowdown", fontsize=11.5)

    ax.spines['top'].set_visible(False)
    ax.spines['right'].set_visible(False)
    ax.yaxis.set_ticks_position('left')
    ax.xaxis.set_ticks_position('bottom')

    xvals = [i for i in range(STEP, 100 + STEP, STEP)]

    # plotting
    # fct_slowdown = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id)
    # result = get_steps_from_raw(fct_slowdown, int(time_start), int(time_end), STEP)
    # fct_slowdown0 = output_dir + "/{id}/{id}_out_fct_Round12.txt".format(id=config_id0)
    fct_slowdown0 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id0)
    result0 = get_steps_from_raw(fct_slowdown0, int(time_start), int(time_end), STEP)
    # fct_slowdown2 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id2)
    # result2 = get_steps_from_raw(fct_slowdown2, int(time_start), int(time_end), STEP)
    fct_slowdown1 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id1)
    result1 = get_steps_from_raw(fct_slowdown1, int(time_start), int(time_end), STEP)
    fct_slowdown3 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id3)
    result3 = get_steps_from_raw(fct_slowdown3, int(time_start), int(time_end), STEP)
    fct_slowdown4 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id4)
    result4 = get_steps_from_raw(fct_slowdown4, int(time_start), int(time_end), STEP)
    # fct_slowdown5 = output_dir + "/{id}/{id}_out_fct.txt".format(id=config_id5)
    # result5 = get_steps_from_raw(fct_slowdown5, int(time_start), int(time_end), STEP)
    ax.plot(xvals,
            result0["p99"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode0))
    # result2 = get_steps_from_raw(fct_slowdown2, int(time_start), int(time_end), STEP)
    # ax.plot(xvals,
            # result2["p99"],
            # markersize=1.0,
            # linewidth=3.0,
            # label="{}".format(schedule_mode2))
    ax.plot(xvals,
            result1["p99"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode1))
    ax.plot(xvals,
            result3["p99"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode3))
    ax.plot(xvals,
            result4["p99"],
            markersize=1.0,
            linewidth=3.0,
            label="{}".format(schedule_mode4))
    # ax.plot(xvals,
            # result5["p99"],
            # markersize=1.0,
            # linewidth=3.0,
            # label="{}".format(schedule_mode5))

    ax.legend(bbox_to_anchor=(0.0, 1.2), loc="upper left", borderaxespad=0,
            frameon=False, fontsize=12, facecolor='white', ncol=2,
            labelspacing=0.4, columnspacing=0.8)

    ax.tick_params(axis="x", rotation=40)
    ax.set_xticks(([0] + xvals)[::2])
    ax.set_xticklabels(([0] + size2str(result0["size"]))[::2], fontsize=10.5)
    ax.set_ylim(bottom=1)
    # ax.set_yscale("log")

    fig.tight_layout()
    ax.grid(which='minor', alpha=0.2)
    ax.grid(which='major', alpha=0.5)
    fig_filename = fig_dir + "/{}.pdf".format("P99_TOPO_{}_LOAD_{}_FC_{}".format(topo, load, config_id0))
    print(fig_filename)
    plt.savefig(fig_filename, transparent=False, bbox_inches='tight')
    plt.close()


    


    



if __name__=="__main__":
    setup()
    main()
