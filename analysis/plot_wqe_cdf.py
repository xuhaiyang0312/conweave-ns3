import matplotlib.pyplot as plt
import numpy as np

def get_pctl(a, p):
	i = int(len(a) * p)
	return a[i]

# 1. 读取数据并分类
size_ranges = {
    "0-1000": [],
    "1000-10000": [],
    "10000-100000": [],
    "100000-1000000": [],
    "1000000-10000000": [],
    "0-100000000": []
}

res = [[i/100.] for i in range(0, 100, 5)]
dataSet = []
with open('/home/seu/repos/ns-3/ns-allinone-3.19/ns-3.19/mix/output/123/123_wqe_out2.txt', 'r') as f:  # 替换为实际文件名
    next(f)  # 跳过标题行
    count=0
    for line in f:
        data = line.split()
        # print(data)
        count = count+1
        if count<200:
            continue
        if len(data) < 14:  # 确保数据完整
            continue
        size = int(data[1])
        accuracy = float(data[13])  # accuracy是最后一列
        dataSet.append(accuracy)
        # completionTime = int(data[8])
        # realSemiCompletionTime = int(data[10])
        # realFullCompletionTime = int(data[11])
        # if realSemiCompletionTime <2000000000:
        #     print("realSemiCompletionTime = ",realSemiCompletionTime)
        #     temp = realFullCompletionTime - 4020
        #     accuracy = abs(temp - completionTime)/temp
        # if 0 <= size < 1000:
        #     size_ranges["0-1000"].append(accuracy)
        # elif 1000 <= size < 10000:
        #     size_ranges["1000-10000"].append(accuracy)
        # elif 10000 <= size < 100000:
        #     size_ranges["10000-100000"].append(accuracy)
        # elif 100000 <= size < 1000000:
        #     size_ranges["100000-1000000"].append(accuracy)
        # elif 1000000 <= size < 10000000:
        #     size_ranges["1000000-10000000"].append(accuracy)
        # if 0 <= size < 100000000:
        #     size_ranges["0-100000000"].append(accuracy)
# CDF of Accuracy
res = [[i/100.] for i in range(0, 100, 5)]
for i in range(0,100,5):
    l = int(i  / 100)
    r = int((i+5)  / 100)
    fct_size = dataSet[l:r]
    fct_size = [[float(x.split(" ")[0]), int(x.split(" ")[1])] for x in fct_size]
    fct = sorted(map(lambda x: x[0], fct_size))
    
    res[int(i/5)].append(fct_size[-1][1]) # flow size
    
    res[int(i/5)].append(sum(fct) / len(fct)) # avg fct
    res[int(i/5)].append(get_pctl(fct, 0.5)) # mid fct
    res[int(i/5)].append(get_pctl(fct, 0.95)) # 95-pct fct
    res[int(i/5)].append(get_pctl(fct, 0.99)) # 99-pct fct
    res[int(i/5)].append(get_pctl(fct, 0.999)) # 99-pct fct        
# 2. 计算各分段的平均值
averages = {}
for key, values in size_ranges.items():
    if values:  # 避免空列表
        # print(values)
        res = 0
        for value in values:
            res +=value
            # res += abs(1-value)
            # if(abs(1-value)<0.2):
                # res = res+1
                # averages[key] = np.mean(values)
        print("key = ",key, " res = ", res, " size = ",len(values),"\n")
        averages[key] = res/len(values)

# 3. 绘制折线图
plt.figure(figsize=(10, 6), dpi=100)

# 准备数据
x_labels = list(averages.keys())
y_values = list(averages.values())

# 创建折线图
plt.plot(x_labels, y_values, 
         marker='o', 
         linestyle='-', 
         color='steelblue',
         linewidth=2,
         markersize=8)

# 添加数据标签
for i, v in enumerate(y_values):
    plt.text(i, v, f"{v:.4f}", 
             ha='center', 
             va='bottom',
             fontsize=9,
             fontweight='bold')

# 设置图表样式
plt.title('不同Size分段的平均Accuracy', fontsize=14, fontweight='bold')
plt.xlabel('Size分段', fontsize=12)
plt.ylabel('平均Accuracy', fontsize=12)
plt.grid(True, linestyle='--', alpha=0.7)
plt.ylim(min(y_values)*0.95, max(y_values)*1.05)  # 自动调整Y轴范围

# 保存并显示
plt.tight_layout()
plt.savefig('size_accuracy_plot.png', dpi=300)
plt.show()