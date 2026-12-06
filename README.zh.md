# zertrth

[English](README.md) | [Русский](README.ru.md) | [中文](README.zh.md)

**特殊值一致性测试台**（specials conformance harness）：跨语言边界的
IEEE-754 特殊值逐位一致性检验。

```
zertrth = 规范 + 测试向量 + 探针 + 裁决器
```

| 部分 | 文件 | 作用 |
|---|---|---|
| **规范** | `include/zertrth.h` | 9 个稳定类别：`normal +0 -0 +Inf -Inf qNaN sNaN subnormal bottom` |
| **测试向量** | `vectors.json` | 逐位测试向量（类似 NIST 测试向量） |
| **探针** | `probes/*` | 各载体上的证人探针（python、js、rust）：读取向量，输出 JSONL 证据 |
| **裁决器** | `src/zertrth.c` (`zt_judge`) | 纯 C 裁决器：按一对位判定 `keeps / silent-loss / distorts` |

探针不裁决，只作证。裁决器不轻信，只比对位。

## 为什么

JavaScript 中 `JSON.stringify(-0)` 返回 `"0"`：符号被静默抹掉。
`JSON.parse(JSON.stringify(NaN))` 返回 `+0`：NaN 冒充数字。
Python 的 `json.dumps(nan)` 输出 `NaN`：超出 JSON 标准。
次正规数在 flush-to-zero 下无声消失。

这些都是载体边界上的静默数值损失。zertrth 让它们可见：
用机器可读的损失矩阵取代口口相传的轶事。

## 损失矩阵（第一版，JSON roundtrip）

| 向量 | 类别 | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|---|
| `-0` | -0 | keeps | **silent-loss** | keeps | keeps | keeps |
| `±Infinity` | Inf | keeps | **distorts** | **crashes** | keeps | keeps |
| `NaN` | qNaN/sNaN | keeps | **distorts** | **crashes** | keeps | keeps |
| `5e-324` | subnormal | keeps | keeps | keeps | keeps | keeps |

证据要点：
- Rust：`"NaN".parse::<f64>()` 在解析阶段就把 sNaN 静默降为 qNaN；
  serde_json 把 ±Inf/NaN 写成 `null`，解析回 f64 会诚实地报错（crashes by design）
- cbor：类别保住，但特殊值被压成半宽（`f97c00`、`f97e00`）
- msgpack：全部逐字节一致 - 迄今第一个完全诚实的载体
- python：roundtrip 保位，但写出非标准字面量（见书写层）

## 书写层（各载体写出什么）

| 类别 | python | node | rust | cbor | msgpack |
|---|---|---|---|---|---|
| -0 | `-0.0` | `0` | `-0.0` | `fb8000000000000000` | 全宽 |
| +Inf | `Infinity` ⚠ | `null` ⚠ | `null` ⚠ | `f97c00` | 全宽 |
| NaN | `NaN` ⚠ | `null` ⚠ | `null` ⚠ | `f97e00` | 全宽 |

⚠ = 超出严格 JSON（RFC 8259 不允许数字取 Infinity/NaN/null）。

完整矩阵：`probes/матрица_потерь.md`，用 `probes/судья_сводка.py` 重建。

## 快速开始

```
make test
./zertrth judge 8000000000000000 0000000000000000
python3 probes/python_json.py vectors.json
```

- `make test` 运行自检与格测试（9 类、位、字面量、payload）
- `judge` 输出一对位的裁决（`-0 -> +0 : silent-loss`）
- 每个探针按 `probes/ПРОТОКОЛ.md` 的契约输出 JSONL 证据

## 端口层（ztwire）

测试台发现损失；端口防止损失。特殊值以惰性字符串标记（"@zt:-0"）穿越任何载体；decode 精确恢复位。

```
python3 tools/ztwire.py encode < data.json > data.zt.json   # 特殊值 -> 标记
# ... 任意载体边界（js、rust、postgres、文件）...
python3 tools/ztwire.py decode < data.zt.json > data.json   # 位精确恢复
```

已在真实 node 边界验证（parse -> stringify -> parse）：
`-0` 的位 `8000000000000000` 存活，NaN 存活，次正规数完好。
`ztwire loss` 报告若无端口会损失什么。

## 路线图

- [ ] 探针：PostgreSQL（float8/jsonb）- issue #5（cbor 与 msgpack 已完成）
- [x] 书写层：JSON 中的非标准字面量（`Infinity`、`NaN`）- issue #3
- [ ] 损失矩阵作为 CI 工件
- [x] 端口层：ztwire 编解码器 - issue #9
- [ ] 原生绑定：pip / npm / crate

## 来源

命名与架构：**human:nol0gin**（"zero truth"，2026 年 11 月）。
内核、测试台与探针：**agent:nevis**（目前为 GLM-5.3），2026 年 12 月。
展示先例：[xgrammar#1119](https://github.com/mlc-ai/xgrammar/pull/1119)
（在整数范围中接受 `-0` 写法）。
