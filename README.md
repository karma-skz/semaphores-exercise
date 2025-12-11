## What we built
A discrete-time, concurrent simulation of a bakery with customers and chefs using POSIX threads, mutexes, condition variables, and semaphores. It enforces limited shop capacity, limited seating, FIFO service queues, and chef-side prioritization of payment over baking.

## How it works
- Time: A clock thread advances a global timestamp once per second. Helpers wait_until/ wait_for_seconds block on a condition variable.
- State & limits: MAX_CAPACITY=25, SOFA_SEATS=4, CHEF_COUNT=4.
- Queues: Lockless nodes with external locking; three FIFOs — standingQ (seats), bakingQ (cakes), paymentQ (cashier).
- Customers: Arrive at given ts → enter if capacity allows → sit or wait → request cake (enqueue baking) → wait for cake → pay (enqueue payment) → leave; per-customer semaphores signal seat, cake_ready, and payment_accepted.
- Chefs: Worker threads waiting on a work_cv; they always handle payment first, then baking. A single cash register is guarded by register_mutex.
- Seating: When a seat frees, next standing customer is signaled to sit.
- Logging: Plain, deterministic logs like “t Customer i action” and “t Chef j …”. Arrivals are sorted by (time,id) to stabilize thread creation.

## Files
- main.c: Input, customer lifecycle, thread orchestration.
- chef.c / chef.h: Chef worker logic and API.
- bakery.c / bakery.h: Timekeeping, globals, logging, seating helper.
- queue.c / queue.h: Minimal generic FIFO.
- Makefile: Build/run targets.

## Build & run
- Build: `make`
- Run: `./bakery < input.txt` or `make run`
- Input lines: “<time> Customer <id>”, terminated by a line containing “<EOF>”.

## Assumptions & notes
- One simulated second = one real second.
- Customers that arrive when inside capacity is full do not enter and produce no logs.
- Payment is serialized via register_mutex; chefs prioritize payments to avoid queueing cash.
- Queues are FIFO; simple, non-blocking API with external locks.

# Fighting for the resources (task writeup)


A office bakery has four ovens, four chefs, and a waiting area that can accommodate four customers on a sofa waiting for their cake to be baked and that has standing room for additional customers. As the office bakery is a new one and small scale, it is limited to accommodate 25 customers. A customer will not enter the office bakery if it is filled to capacity with other customers.

Once inside, the customer takes a seat on the sofa or stands if the sofa is filled. When a chef is free, the customer that has been on the sofa the longest is served and, if there are any standing customers, the one that has been in the shop the longest takes a seat on the sofa.

When a customer’s cake is finished, any chef can accept payment, but because there is only one cash register, payment is accepted for one customer at a time. There is no separate staff as this a small office bakery. Chefs handle payment and also bake the cakes. Chefs divide their time among baking cakes, accepting payment, and learning new recipes while waiting for a customer.

In other words to make the question clear, the following  constraints apply:
- Customers on arriving the office bakery invoke the following functions in order: enteroffice bakery, sitOnSofa, getcake, pay.
- Chefs invoke bakecake and acceptPayment. They should prioritise taking money over baking cake.
- Customers cannot invoke enterofficebakery if the shop is at capacity.
- If the sofa is full, an arriving customer cannot invoke sitOnSofa.
- When a customer invokes getcake there should be a corresponding chef executing bakecake concurrently, and vice versa.
- It should be possible for up to four customers to execute get cake concurrently, and up to four chefs to execute bakecake concurrently.
- The customer has to pay before the chef can acceptPayment.
- The chef must acceptPayment before the customer can exit. Chefs ids are 1,2,3,4 Note: Take every action which customer performs takes 1 second. That means Customer entering to sitting in sofa takes 1 second. But chef’s action baking cake and accepting payment takes 2 seconds.
- Once the customer sits on sofa, the seat is reserved for him till he leaves after the payment.
- Any action cannot be split. If a person initiated an action, he should continue till he is done. For example, chef should give 2 seconds for payment. He cannot split it.

## Input :

```
<time_stamp> Customer <id>
you should accept customers till a <EOF> flag.
```
Example :
```
1 Customer 254367

2 Customer 24568

3 Customer 123456

<EOF>
```

## Output :
```
<time_stamp> <Customer/Chef> <id> <actions>
```

### Example 1

**Input**

```
10 Customer 1
11 Customer 2
12 Customer 3
<EOF>
```

**Possible Output Flow**

```
10 Customer 1 enters
11 Customer 2 enters
11 Customer 1 sits
12 Customer 2 sits
12 Customer 1 requests cake
12 Customer 3 enters
13 Chef 2 bakes for Customer 1
13 Customer 3 sits
13 Customer 2 requests cake
14 Chef 1 bakes for Customer 2
14 Customer 3 requests cake
15 Customer 1 pays
15 Chef 3 bakes for Customer 3
16 Customer 2 pays
16 Chef 2 accepts payment for Customer 1
17 Customer 3 pays
18 Customer 1 leaves
18 Chef 1 accepts payment for Customer 2
20 Customer 2 leaves
20 Chef 3 accepts payment for Customer 3
22 Customer 3 leaves
```

---

### Example 2

**Input**

```
21 Customer 1245
22 Customer 2356
23 Customer 3157
24 Customer 4890
25 Customer 5123
26 Customer 6382
<EOF>
```

**Possible Output Flow**

```
21 Customer 1245 enters
22 Customer 2356 enters
22 Customer 1245 sits                   
23 Customer 3157 enters
23 Customer 1245 requests cake
23 Customer 2356 sits                   
24 Customer 4890 enters
24 Chef 1 bakes for Customer 1245       
24 Customer 2356 requests cake
24 Customer 3157 sits                   
25 Customer 5123 enters
25 Chef 2 bakes for Customer 2356       
25 Customer 3157 requests cake
25 Customer 4890 sits                   
26 Customer 6382 enters                
26 Chef 3 bakes for Customer 3157       
26 Customer 4890 requests cake
26 Customer 1245 pays                   
27 Chef 1 accepts payment for Customer 1245  
27 Customer 2356 pays                   
27 Chef 4 bakes for Customer 4890       
28 Customer 6382 requests cake
28 Customer 3157 pays                   
29 Customer 1245 leaves                
29 Customer 5123 sits                   
29 Chef 2 accepts payment for Customer 2356  
29 Customer 4890 pays                   
30 Customer 5123 requests cake
30 Chef 1 bakes for Customer 5123       
31 Customer 2356 leaves                 
32 Customer 6382 sits                   
31 Chef 3 accepts payment for Customer 3157  
31 Customer 5123 pays                   
33 Customer 6382 requests cake
33 Customer 3157 leaves                 
33 Chef 4 accepts payment for Customer 4890  
34 Customer 6382 pays                   
34 Chef 4 bakes for Customer 6382       
35 Customer 4890 leaves                 
35 Chef 1 accepts payment for Customer 5123  
37 Customer 5123 leaves                 
37 Chef 2 accepts payment for Customer 6382  
39 Customer 6382 leaves
```


Customer actions enters/sits/requests cake/pays/leaves 

Chef actions bakes/accept payments.

you don’t need to print chef learning new recipes

#### Note: As this is a multithreading assignment, you should use threads. Each of the chef is a thread and each of customer is another thread.

---
