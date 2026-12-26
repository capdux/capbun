// Hardcoded module "node:cluster"

const isMainThread = Bun.isMainThread;
const isPrimary = process.env.NODE_UNIQUE_ID == null;
const cluster = isPrimary ? require("internal/cluster/primary") : require("internal/cluster/child");
export default cluster;

//
//

function initializeClusterIPC() {
  if (!isPrimary && process.argv[1] && process.env.NODE_UNIQUE_ID) {
    cluster._setupWorker();
    // Make sure it's not accidentally inherited by child processes.
    delete process.env.NODE_UNIQUE_ID;
  }
}

if (isMainThread) {
  initializeClusterIPC();
}
