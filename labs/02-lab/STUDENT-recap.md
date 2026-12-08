# Lab 02 recap: scheduling is part of the system design

Lab 01 proved that the toolchain can build and run an RTEMS task. This lab asks a different question: when several tasks are ready, which one gets the processor, and what happens when tasks share resources?

## 1. Fixed-priority preemptive scheduling

The STM32F407 is a single-core processor. At a scheduling decision, an RTEMS uniprocessor scheduler chooses the highest-priority ready task. In the Classic API, a numerically smaller priority value represents a higher priority.

The default RTEMS uniprocessor scheduler is the Deterministic Priority Scheduler. It keeps a FIFO queue for each priority and uses a bitmap to locate the highest-priority ready queue. Its scheduling work is predictable, at the cost of a fixed RAM footprint.

RTEMS also provides a Simple Priority Scheduler. It has the same priority/preemption behaviour but uses one ready-task list and a linear search. It can save RAM in small configurations with few ready tasks.

## 2. Priority inversion

The experiment creates three tasks:

- **Low** owns a binary semaphore used as a mutex.
- **High** needs that mutex and blocks while Low owns it.
- **Medium** does unrelated CPU-bound work.

Without a locking protocol, Medium can preempt Low. High cannot run because it is blocked, and Low cannot run because Medium has a higher priority. The unrelated Medium task therefore delays High. This is priority inversion.

The event trace is more useful than printing timestamps from inside the experiment. UART output takes time and changes the schedule being measured, so the tasks record event IDs in RAM and print them after the experiment.

## 3. Priority inheritance

The RTEMS semaphore manager supports priority inheritance on local binary semaphores that use priority-based wait queues. When High blocks on the mutex, RTEMS temporarily raises Low's effective priority to High's priority. Low can then run, release the resource, and allow High to proceed. Once the mutex is released, Low returns to its original priority unless another waiter still requires inheritance.

In this lab the mutex attribute is selected by `LAB02_USE_INHERITANCE`:

```c
RTEMS_BINARY_SEMAPHORE | RTEMS_PRIORITY | RTEMS_NO_INHERIT_PRIORITY
```

or:

```c
RTEMS_BINARY_SEMAPHORE | RTEMS_PRIORITY | RTEMS_INHERIT_PRIORITY
```

Priority inheritance is not a substitute for good lock design. Keep critical sections short, avoid blocking while holding a resource, and define a lock order when several resources are involved.

## 4. Rate-monotonic periods

The Rate Monotonic Manager is a Classic API service for periodic execution. A task creates a period object and calls `rtems_rate_monotonic_period()` to start the first period and wait for subsequent releases. RTEMS tracks period counts and missed periods, and also supports CPU and wall-time statistics depending on the configured build.

Rate-monotonic scheduling (RMS) assigns fixed priorities according to period: a shorter period receives a higher priority. RMS is a scheduling analysis/assignment rule, while the Rate Monotonic Manager is the RTEMS API that provides periodic release and statistics services. They are related, but they are not the same thing.

A 1 ms RTEMS tick makes the 20 ms and 50 ms periods in this exercise integer tick counts. The synthetic workload is not a calibrated execution-time measurement. It is a safe way to explore how changing the period and work parameters affects missed-period counts.

## 5. Other RTEMS scheduler choices

RTEMS has more than one uniprocessor scheduler implementation. Current RTEMS 7 documentation describes:

| Scheduler | Main idea | Relevance to this board |
|---|---|---|
| Deterministic Priority | Fixed-priority preemptive scheduling with per-priority FIFO queues | Default choice for this lab |
| Simple Priority | Same scheduling behaviour with a single ready list and linear insertion search | Useful when RAM is more constrained than task count |
| EDF | Earliest Deadline First; tasks declare deadlines through Rate Monotonic Manager periods | Possible single-core extension |
| CBS | Constant Bandwidth Server; budget-aware EDF extension for temporal isolation | Possible advanced extension |

The F407 is single-core, so the SMP schedulers are not the focus here. Do not claim that EDF or CBS is unique to RTEMS. The notable point is that RTEMS offers these as selectable scheduler implementations and provides the Classic API and configuration hooks to use them.

This workshop does not switch the F407 BSP to EDF or CBS in the core exercise. Treat that as an advanced extension after the fixed-priority and PI experiments are stable.

## 6. What to remember

- Priority values are not execution-time guarantees.
- A shared resource can introduce priority inversion.
- RTEMS supports priority inheritance and priority ceiling protocols for suitable semaphore configurations.
- A periodic task must finish its work before the next deadline if it is to avoid a missed period.
- Rate-monotonic analysis depends on assumptions about task periods, execution times, blocking and overhead. A count of missed periods is useful evidence, not a complete schedulability proof.
- Do not print from hard timing loops. Record first, report later.

## Further reading

- [RTEMS Classic API Guide: Uniprocessor Schedulers](https://docs.rtems.org/docs/main/c-user/scheduling-concepts/uniprocessor-schedulers.html)
- [RTEMS Classic API Guide: Rate Monotonic Manager](https://docs.rtems.org/docs/main/c-user/rate-monotonic/index.html)
- [RTEMS Classic API Guide: Semaphore Manager](https://docs.rtems.org/docs/main/c-user/semaphore/index.html)
