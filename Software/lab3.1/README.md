# Image Processing Pipeline on RP2350 (FreeRTOS & SDF Model)

## 1. 任务背景与目标 (Task Context & Objectives)
本项目基于 KTH IL2212 Laboratory 3，目标是在 **Raspberry Pi RP2350** 嵌入式平台上实现一个实时的图像处理流水线。
任务要求将图像数据（PPM格式）从原始 RGB 转换为灰度（Grayscale），最终输出为 ASCII 字符画。

**核心约束**：
- **实时性**：必须在 FreeRTOS 实时操作系统调度下运行。
- **模型驱动**：必须严格遵循 **SDF (Synchronous Data Flow)** 计算模型。
- **吞吐量控制**：graySDF 演员（Actor）消费速率为 3:1，asciiSDF 演员消费速率为 1:1。

## 2. 原始方案分析与痛点 (Legacy Analysis)
在 1.0 版本的初始实现中，代码展现了典型的“非结构化”嵌入式开发问题：
- **逻辑缠绕**：FreeRTOS 任务句柄、队列读写、硬件配置与图像算法混合在单文件 main.c 中，违背了关注点分离（SoC）原则。
- **SDF 违规**：缺乏统一的 Actor 执行引擎。消费速率完全依赖手动循环控制，导致系统在增加新任务（如 Task 3 的 Resize）时极易出错。
- **性能瓶颈**：算法层大量使用双精度浮点数 (double)。在 RP2350 这类资源受限的微控制器上，不必要的浮点运算严重拉低了吞吐量（Throughput）。

## 3. 重构解题思路 (Solving Strategy)
为了提升代码的健壮性与可移植性，我们采用了**三层解耦架构**：
1. **抽象调度层**：通过封装通用的 actor11SDF 模板，将“如何读写队列”与“如何执行算法”彻底分离。
2. **纯算法层**：将算法原子化，使其不依赖于任何特定的操作系统（RTOS）或硬件接口，便于在 Bare-metal 和 RTOS 之间无缝切换。
3. **任务封装层**：利用 FreeRTOS Task 机制提供并发性，确保流水线的每个阶段可以并行处理数据。

## 4. 软件架构设计 (Software Architecture)
代码结构重组如下，形成了 2.0 版本的模块化体系：

- **sdf_engine.c/h (Engine)**：核心调度器。实现标准 Actor 火力点（Firing Logic），负责 Token 的消费与生产协议。
- **sdf_functions.c/h (Logic)**：纯计算函数库。包含 f_grayscale 和 f_ascii，专注于数据转换逻辑。
- **sdf_actors.c/h (Wrapper)**：RTOS 任务包装器。将 SDF 引擎映射到 FreeRTOS 调度器中。
- **main.c (App)**：系统的粘合剂（Glue Code）。负责创建三级流水线队列（RGB, Gray, ASCII）及启动内核。

## 5. 关键优化与成果 (Optimizations & Results)
- **定点化改造 (Fixed-point Arithmetic)**：将灰度公式重构为整数移位运算 (weighted >> 4)。实测显著降低了 CPU 周期占用，为多核优化留出了性能余量。
- **缓存一致性保证**：通过结构化的 token 定义（Union 类型），确保了内存访问的对齐与类型安全。
- **标准化接口**：代码现在完全符合 KTH 实验手册要求的 C 语言模板，能够轻松应对多核（Multi-core）任务分配的复杂性。

---
*Documentation strictly maintained by Phoebe (MosaMatrix) for Boss Luyu.*
