"""生成 C++ 单元测试用的参考数值。

用 Python 的 fractions 做精确有理数运算（比 numpy 的浮点更严格），
再和 numpy 的结果对拍（若环境里有 numpy）。
输出直接粘进 tests/test_math.cpp。
"""
from fractions import Fraction as F

def inv4(rows):
    """4x4 逆矩阵（精确有理数）"""
    n = 4
    a = [list(map(F, r)) + [F(1) if i == j else F(0) for j in range(n)] for i, r in enumerate(rows)]
    for col in range(n):
        piv = next(r for r in range(col, n) if a[r][col] != 0)
        a[col], a[piv] = a[piv], a[col]
        p = a[col][col]
        a[col] = [v / p for v in a[col]]
        for r in range(n):
            if r != col and a[r][col] != 0:
                f = a[r][col]
                a[r] = [x - f * y for x, y in zip(a[r], a[col])]
    return [row[n:] for row in a]

A = [
    [2, 1, 0, 3],
    [1, 4, 2, 0],
    [0, 2, 5, 1],
    [1, 0, 1, 2],
]

inv = inv4(A)
print("// A = [[2,1,0,3],[1,4,2,0],[0,2,5,1],[1,0,1,2]]")
print("// A^-1 =")
for r in inv:
    print("    {" + ", ".join(f"{float(v):.9f}f" for v in r) + "},")

# 乘法对照：B = A * A
prod = [[sum(A[i][k] * A[k][j] for k in range(4)) for j in range(4)] for i in range(4)]
print("// A * A =")
for r in prod:
    print("    {" + ", ".join(f"{float(v):.9f}f" for v in r) + "},")

# numpy 对拍
try:
    import numpy as np
    Am = np.array(A, dtype=float)
    np_inv = np.linalg.inv(Am)
    np_prod = Am @ Am
    max_diff = max(abs(float(np_inv[i][j]) - float(inv[i][j])) for i in range(4) for j in range(4))
    print(f"// numpy 对拍：最大偏差 = {max_diff:.3e}")
    print(f"// numpy A@A[0][0] = {np_prod[0][0]:.9f}")
except ImportError:
    print("// numpy 不可用：使用 fractions 精确解作为参考值")
