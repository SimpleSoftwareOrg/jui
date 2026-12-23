// Scenarios side by side: worker threads, as many as there are cores, run one scenario each at a time, and the results are handed on
// in the order of the list, so a run prints what a run one by one prints. JOBS sets the number; with JUI_FRAMES the run times its frames
// and takes one scenario after the other, whatever JOBS says: side by side they would time each other.
import { availableParallelism } from 'node:os';
import { Worker, parentPort } from 'node:worker_threads';

const most = 8;

export function inOrder(script, workerData, items, report) {
  const jobs = process.env.JUI_FRAMES ? 1 : Math.min(Number(process.env.JOBS) || Math.min(availableParallelism(), most), items.length);
  const done = new Map();
  let given = 0;
  let reported = 0;
  return new Promise((resolve, reject) => {
    if (!items.length) resolve();
    for (let count = 0; count < jobs; count++) {
      const worker = new Worker(script, { workerData });
      const next = () => {
        if (given < items.length) worker.postMessage({ index: given, item: items[given++] });
        else worker.terminate();
      };
      worker.on('message', ({ index, result }) => {
        done.set(index, result);
        for (; done.has(reported); reported++) {
          report(done.get(reported));
          done.delete(reported);
        }
        if (reported === items.length) resolve();
        next();
      });
      worker.on('error', reject);
      next();
    }
  });
}

// The worker's side: `job` for every item it is handed.
export function serveJobs(job) {
  parentPort.on('message', async ({ index, item }) => parentPort.postMessage({ index, result: await job(item) }));
}
