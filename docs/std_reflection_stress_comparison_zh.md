# C++26 `std::meta` 与宏压力测试对比

状态：2026-12-05，GCC 16.2.1，Ninja，Release，Linux x86-64。

对比对象：

- `tools/generate_stress_project.py` 生成的宏后端压力项目
- `tools/generate_std_stress_project.py` 生成的 `std::meta` 变体

两者包含相同的类、字段和 checksum 方法。

## 生成代码的差异

- **宏项目：** 每个成员通过 `Info::Registry::_field` / `Info::Registry::_checksum` 访问，生成的 main 每个字段一次验证调用。
- **std 项目：** 每个类用 `SRefl::for_each_field` 和 `SRefl::for_each_method` 遍历，生成的 main 每类一个循环。

这是两种后端各自的惯用写法，不是纯粹的前端内部对比。宏项目使用 C++20；std 项目需要 C++26 + `-freflection`。

## 复现

```bash
python3 tools/compare_stress_backends.py --count 100 --fields-per-class 20 --inheritance-chain 10
```

## 结果

### 100 类 × 20 字段，继承链 10

| 后端      | 构建（ms） | 二进制（字节） | 运行时验证（ns） | 元数据检查（ns） | 值检查（ns） |
| --------- | ---------: | -------------: | ---------------: | ---------------: | -----------: |
| 宏 C++20  |  15,224.03 |      1,576,752 |          106,593 |           66,342 |       40,251 |
| std C++26 |   3,023.19 |        271,848 |           82,405 |           45,256 |       37,149 |
| std / 宏  |     0.199× |         0.172× |           0.773× |           0.682× |       0.923× |

### 50 类 × 10 字段，继承链 10

| 后端      | 构建（ms） | 二进制（字节） | 运行时验证（ns） | 元数据检查（ns） | 值检查（ns） |
| --------- | ---------: | -------------: | ---------------: | ---------------: | -----------: |
| 宏 C++20  |   4,770.05 |        508,744 |           20,806 |            9,429 |       11,377 |
| std C++26 |   1,569.15 |        111,336 |           21,448 |           11,171 |       10,277 |
| std / 宏  |     0.329× |         0.219× |           1.031× |           1.185× |       0.903× |

## 解读

- 在这个反射密集型生成负载上，std::meta 后端扩展性更好：100×20 时构建约**快 5×**，二进制约**小 5.8×**。
- 运行时验证接近；100×20 时 std 略快，50×10 时差异只有几个百分点。
- 这不与小型微基准（`std_reflection_benchmark.md` 中 std 更慢）矛盾：小型宏-only TU 没有多少逐字段模板/注册代码可摊薄，而压力项目把宏注册和验证路径重复了成千上万次。
- 宏项目二进制更大，是因为 `Registry::_field` 命名成员和逐字段 `field_traits` 实例化都被写进镜像；std 使用紧凑的遍历代码。
- 两个变体的 main 不同，所以这个对比衡量的是“两种后端惯用 API 的成本”，而不只是编译器前端本身。

## 决定

`MICS_STD_REFLECTION` **默认继续保持 OFF**，等 GCC 反射更稳定、注解限制解决后再考虑。对于反射密集型项目，压力测试结果是启用该后端的有力依据。

## 宏 compact-table 实验

第三个原型 `tools/generate_compact_stress_project.py` 使用 MICS 的 `SKL_RFS_TABLE_*` / `SKL_RFS_METHOD_TABLE_*` 宏。每类生成一张扁平的同质表：

```cpp
SKL_RFS_TABLE_BEGIN(fields_0001)
SKL_RFS_TABLE_FIELD(TrashClass0001, field_000)
SKL_RFS_TABLE_END()
```

同样的 100×20 类体通过遍历表验证，没有逐字段 `field_traits` 类型，也没有逐字段验证调用。使用 `--include-compact`：

```bash
python3 tools/compare_stress_backends.py --count 100 --fields-per-class 20 --inheritance-chain 10 --include-compact
```

| 后端          | 构建（ms） | 二进制（字节） | 运行时验证（ns） |
| ------------- | ---------: | -------------: | ---------------: |
| 宏命名式      |  15,352.83 |      1,576,752 |          103,098 |
| std C++26     |   3,195.81 |        271,848 |           87,303 |
| compact table |   1,751.76 |        230,568 |           33,670 |
| compact / 宏  |     0.114× |         0.146× |           0.327× |

compact 的运行时不可直接比较：它没有逐字段计时，而且表是同质的（`int32_t` 字段 + 已知 `checksum` 签名）。真正有意义的是构建和二进制两列。

这个原型使用 `CT/Table.h`；表是同质的（每种字段类型/方法签名一张表）。它说明命名式宏后端的主要成本是逐字段的 `field_traits` / `Registry::_field` 物化和逐字段验证代码，而不是 C++20 语言本身。
