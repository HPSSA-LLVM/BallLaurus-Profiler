#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/DomTreeUpdater.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/NoFolder.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

// only needed for printing
#include <assert.h>
#include <iostream>
#include <bits/stdc++.h>

using namespace llvm;
using namespace std;

namespace
{

  struct ModifyBuildCFG : public PassInfoMixin<ModifyBuildCFG>
  {

    PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM)
    {
      if (F.getName() != "main")
        return PreservedAnalyses::all();

      // // What precursors/pre-passes are needed. Define.
      // LoopInfo &getLI = FAM.getResult<llvm::LoopAnalysis>(F);
      // DominatorTree &DT = FAM.getResult<DominatorTreeAnalysis>(F);
      // PostDominatorTree &PDT = FAM.getResult<PostDominatorTreeAnalysis>(F);

      // /**
      //  * @brief Loop Info Analysis
      //  */
      // if (getLI.empty())
      //   std::cout << "No Loops ! \n\n";
      // else
      //   getLI.print(errs());

      // /**
      //  * @brief Print Dominator Tree to llvm::errs()
      //  */
      // DT.print(errs());

      // What we intend do do in the pass starts here.

      LLVMContext &Ctx = F.getContext();

      vector<BasicBlock *> exits;
      map<BasicBlock *, int> numpaths;
      map<pair<BasicBlock *, BasicBlock *>, int> val;

      // Contains directed edges
      map<BasicBlock *, vector<BasicBlock *>> adj;

      ReversePostOrderTraversal<Function *> RPOT1(&F);
      // reverse(RPOT1.begin(), RPOT1.end());

      BasicBlock *entry;

      for (auto *BB : RPOT1)
      {
        if (BB->getName().str() == "entry")
        {
          entry = BB;
        }

        numpaths[BB] = 0;
        vector<BasicBlock *> temp;

        for (BasicBlock *nextBB : successors(BB))
        {
          val[{BB, nextBB}] = 0;
          temp.push_back(nextBB);
        }

        adj[BB] = temp;
      }

      reverse(RPOT1.begin(), RPOT1.end());

      for (auto *BB : RPOT1)
      {

        if (adj[BB].size() == 0)
        {
          numpaths[BB] = 1;
          exits.push_back(BB);
        }

        else
        {
          numpaths[BB] = 0;
          for (auto nextBB : adj[BB])
          {
            val[{BB, nextBB}] = numpaths[BB];
            numpaths[BB] += numpaths[nextBB];
          }
        }
      }

      errs() << "\n";
      errs() << "\n";

      errs() << "Value of edges" << "\n";
      errs() << "\n";

      for (auto &it : val)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      errs() << "Numpaths for vertices :" << "\n";
      errs() << "\n";

      for (auto &it : numpaths)
      {
        errs() << (it.first)->getName().str() << "   " << it.second << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      ////////////////////////////////////////////////////////////////////////
      // Computing spanning tree considering the CFG to be unweighted graph.//
      // Back-edges from leaf nodes to entry block has been included./////////
      ////////////////////////////////////////////////////////////////////////

      // Since computation of numpaths has been done, we can add the back edges from exit block to entry block to the adj data structure

      // undirected_adj is the adjecency list for undirected graph, also including edges between leaf blocks and entry block
      unordered_map<BasicBlock *, vector<BasicBlock *>> undirected_adj;

      for (auto *BB : RPOT1)
      {
        if (adj[BB].empty())
        {

          // including the back edges from leaf blocks to entry block
          undirected_adj[BB].push_back(entry);
          undirected_adj[entry].push_back(BB);
          adj[BB].push_back(entry);

          val[{BB, entry}] = 0;
        }

        int n = adj[BB].size();
        for (int i = 0; i < n; i++)
        {
          BasicBlock *neighbour = adj[BB][i];
          undirected_adj[BB].push_back(neighbour);
          undirected_adj[neighbour].push_back(BB);
        }
      }

      unordered_map<BasicBlock *, bool> vis;
      for (auto *BB : RPOT1)
      {
        vis[BB] = false;
      }
      vis[entry] = true;

      queue<BasicBlock *> q;
      q.push(entry);

      vector<pair<BasicBlock *, BasicBlock *>> spanning_tree;

      while (!q.empty())
      {
        BasicBlock *curr = q.front();
        q.pop();

        for (auto neighbour : undirected_adj[curr])
        {

          if (!vis[neighbour])
          {
            vis[neighbour] = true;
            spanning_tree.push_back({curr, neighbour});
            q.push(neighbour);
          }
        }
      }

      errs() << "\n";
      errs() << "Spanning tree :" << "\n";
      errs() << "\n";

      for (auto it : spanning_tree)
      {
        errs() << (it.first)->getName().str() << "   " << (it.second)->getName().str() << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      //////////////////////////////////////////////////////////////////////
      // Applying Ba194 algorithm to compute increment for all chord edges//
      //////////////////////////////////////////////////////////////////////

      // Restructuring the spanning_tree, such that each edge is according to the direction in CFG
      for (int i = 0; i < spanning_tree.size(); i++)
      {

        BasicBlock *BB1 = spanning_tree[i].first;
        BasicBlock *BB2 = spanning_tree[i].second;

        if (BB1 == entry && adj[BB2].size() == 1 && adj[BB2][0] == entry)
        {
          spanning_tree[i] = {BB2, BB1};
          continue;
        }

        bool flag = false;

        for (BasicBlock *nextBB : adj[BB1])
        {
          if (nextBB == BB2)
          {
            flag = true;
            break;
          }
        }
        // if(!flag && BB1 == entry) spanning_tree[i] =

        if (!flag)
          spanning_tree[i] = {BB2, BB1};
      }

      errs() << "Spanning tree after restructuring :" << "\n";
      errs() << "\n";

      for (auto it : spanning_tree)
      {
        errs() << (it.first)->getName().str() << "   " << (it.second)->getName().str() << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      // stores Inc(e) for each chord edge
      map<pair<BasicBlock *, BasicBlock *>, int> Inc;

      for (auto *BB : RPOT1)
      {

        int n = adj[BB].size();
        for (int i = 0; i < n; i++)
        {
          Inc[{BB, adj[BB][i]}] = 0;
        }
      }

      for (auto it : spanning_tree)
      {
        Inc.erase({it.first, it.second});
      }

      errs() << "Initial state of Inc(e)" << "\n";
      errs() << "\n";

      for (auto &it : Inc)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      DFS(0, entry, {NULL, NULL}, val, Inc, spanning_tree);
      for (auto &it : Inc)
      {
        Inc[it.first] += val[it.first];
      }

      errs() << "Final state of Inc(e)" << "\n";
      errs() << "\n";

      for (auto &it : Inc)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      Type *int32Type = Type::getInt32Ty(Ctx);

      BasicBlock::iterator IP = entry->getFirstInsertionPt();
      IRBuilder<NoFolder> IRB(&(*IP));
      Value *arraySizeValue = ConstantInt::get(Type::getInt32Ty(Ctx), numpaths[entry]);

      // Initiliasing count array with 0 values
      Value *count = IRB.CreateAlloca(int32Type, arraySizeValue, "countArray");
      Value *initialValueToStore = ConstantInt::get(Type::getInt32Ty(Ctx), 0);

      for (int i = 0; i < numpaths[entry]; i++)
      {
        Value *index = ConstantInt::get(Type::getInt32Ty(Ctx), i);
        Value *elementPtr = IRB.CreateGEP(int32Type, count, index, "elementPtr");
        IRB.CreateStore(initialValueToStore, elementPtr);
      }

      // Declaring the variable r
      Value *r = IRB.CreateAlloca(int32Type, nullptr, "variable_r");
      IRB.CreateStore(initialValueToStore, r);

      // The map maintains record of chords if they are instrumented or not
      map<pair<BasicBlock *, BasicBlock *>, bool> Chord_instrumented;

      for (auto *BB : RPOT1)
      {
        int n = adj[BB].size();
        for (int i = 0; i < n; i++)
        {
          Chord_instrumented[{BB, adj[BB][i]}] = false;
        }
      }

      for (auto it : spanning_tree)
      {
        Chord_instrumented.erase({it.first, it.second});
      }

      // The map contains details about edges and corresponding instrumentation

      // 0 x => r = x;
      // 1 x => r += x;
      // 2 x => count[x]++;
      // 3 x => count[r+x]++;
      map<pair<BasicBlock *, BasicBlock *>, pair<int, int>> Instrumentation;

      // Assumption : The entry block need not enter again in the queue in first loop.
      //              The exit blocks need not enter again in the queue in the second loop.

      queue<BasicBlock *> WS;
      WS.push(entry);

      while (!WS.empty())
      {
        BasicBlock *v = WS.front();
        WS.pop();

        for (BasicBlock *w : adj[v])
        {
          if (Inc.find({v, w}) != Inc.end())
          {
            Instrumentation[{v, w}] = {0, Inc[{v, w}]};
            Chord_instrumented[{v, w}] = true;
          }
          else
          {
            bool onlyIncomingEdge = true;
            for (BasicBlock *pred : predecessors(w))
            {
              if (pred != v)
              {
                onlyIncomingEdge = false;
                break;
              }
            }

            if (onlyIncomingEdge)
            {
              WS.push(w);
            }
            else
            {
              Instrumentation[{v, w}] = {0, 0};
              Chord_instrumented[{v, w}] = true;
            }
          }
        }
      }

      for (BasicBlock *BB : exits)
      {
        WS.push(BB);
      }

      while (!WS.empty())
      {

        BasicBlock *w = WS.front();
        WS.pop();

        for (BasicBlock *v : predecessors(w))
        {

          if (Inc.find({v, w}) != Inc.end())
          {
            if ((Instrumentation.find({v, w}) != Instrumentation.end()) && (Instrumentation[{v, w}] == make_pair(0, Inc[{v, w}])))
            {
              Instrumentation[{v, w}] = {2, Inc[{v, w}]};
              Chord_instrumented[{v, w}] = true;
            }
            else
            {
              Instrumentation[{v, w}] = {3, Inc[{v, w}]};
              Chord_instrumented[{v, w}] = true;
            }
          }
          else
          {
            bool onlyOutgoingEdge = true;
            for (BasicBlock *succ : successors(v))
            {
              if (succ != w)
              {
                onlyOutgoingEdge = false;
                break;
              }
            }

            if (onlyOutgoingEdge)
              WS.push(v);
            else
            {
              Instrumentation[{v, w}] = {3, 0};
              Chord_instrumented[{v, w}] = true;
            }
          }
        }
      }

      for (auto &it : Chord_instrumented)
      {
        if (it.second == false)
        {
          Instrumentation[it.first] = {1, Inc[{it.first}]};
        }
      }

      errs() << "Instrumentations needed: " << "\n\n";

      for (auto &it : Instrumentation)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second).first << "   " << (it.second).second << "\n";
      }
      errs() << "\n";

      // for(BasicBlock* succ : successors(entry)){
      //   BasicBlock::iterator IP1 = succ->getFirstInsertionPt();
      //   IRBuilder<NoFolder> IRB1(&(*IP1));

      //   Value *loadedValue = IRB1.CreateLoad(Type::getInt32Ty(Ctx), r, "loaded_r");

      //   // Increment the value by 1
      //   Value *incrementedValue = IRB1.CreateAdd(loadedValue, ConstantInt::get(Type::getInt32Ty(Ctx), 1), "incremented_r");

      //   // Store the incremented value back to the variable
      //   IRB1.CreateStore(incrementedValue, r);
      // }

      // Adding instrumentations to the CFG

      for (auto &it : Instrumentation)
      {
        int task = it.second.first;
        int x = it.second.second;

        BasicBlock *insertedBB = SplitEdge(it.first.first, it.first.second);
        BasicBlock::iterator IP1 = insertedBB->getFirstInsertionPt();
        IRBuilder<NoFolder> IRB1(&(*IP1));

        if (task == 0)
        {
          Value *valueToStore = ConstantInt::get(Type::getInt32Ty(Ctx), x);
          IRB1.CreateStore(valueToStore, r);
        }
        else if (task == 1)
        {
          Value *loadedValue = IRB1.CreateLoad(Type::getInt32Ty(Ctx), r, "loaded_r");
          Value *incrementedValue = IRB1.CreateAdd(loadedValue, ConstantInt::get(Type::getInt32Ty(Ctx), x), "incremented_r");
          IRB1.CreateStore(incrementedValue, r);
        }
        else if (task == 2)
        {
          Value *index = ConstantInt::get(Type::getInt32Ty(Ctx), x);
          Value *elementPtr = IRB1.CreateGEP(int32Type, count, index, "elementPtr");
          Value *valueToStore = ConstantInt::get(Type::getInt32Ty(Ctx), 1);
          IRB1.CreateStore(valueToStore, elementPtr);
        }
        else
        {
          Value *loadedValue = IRB1.CreateLoad(Type::getInt32Ty(Ctx), r, "loaded_r");
          Value *index = IRB1.CreateAdd(loadedValue, ConstantInt::get(Type::getInt32Ty(Ctx), x), "incremented_r");
          Value *elementPtr = IRB1.CreateGEP(int32Type, count, index, "elementPtr");
          Value *valueToStore = ConstantInt::get(Type::getInt32Ty(Ctx), 1);
          IRB1.CreateStore(valueToStore, elementPtr);
        }
      }

      // Preserve previous analysis in the pass. Like Dominator information.
      // THe pass we made does not modify that.
      return PreservedAnalyses::none();
    }

    int Dir(pair<BasicBlock *, BasicBlock *> e, pair<BasicBlock *, BasicBlock *> f)
    {

      if (e.first == NULL && e.second == NULL)
      {
        return 1;
      }
      if (e.first == f.second || e.second == f.first)
      {
        return 1;
      }
      return -1;
    }

    void DFS(
        int events,
        BasicBlock *v,
        pair<BasicBlock *, BasicBlock *> e,
        map<pair<BasicBlock *, BasicBlock *>, int> &val,
        map<pair<BasicBlock *, BasicBlock *>, int> &Inc,
        vector<pair<BasicBlock *, BasicBlock *>> &spanning_tree)
    {

      for (auto f : spanning_tree)
      {
        if ((e != f) && v == f.second)
        {
          DFS(Dir(e, f) * events + val[f], f.first, f, val, Inc, spanning_tree);
        }
      }

      for (auto f : spanning_tree)
      {
        if ((e != f) && v == f.first)
        {
          DFS(Dir(e, f) * events + val[f], f.second, f, val, Inc, spanning_tree);
        }
      }

      for (auto &it : Inc)
      {
        pair<BasicBlock *, BasicBlock *> f = it.first;
        if (v == f.first || v == f.second)
        {
          Inc[f] += Dir(e, f) * events;
        }
      }
    }
  };
} // namespace

// Registering the pass.
extern "C" ::llvm::PassPluginLibraryInfo LLVM_ATTRIBUTE_WEAK
llvmGetPassPluginInfo()
{
  return {LLVM_PLUGIN_API_VERSION, "ModifyBuildCFG", "v0.1",
          [](PassBuilder &PB)
          {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>)
                {
                  if (Name == "ball-larus-path-profiler")
                  {
                    FPM.addPass(ModifyBuildCFG());
                    return true;
                  }
                  return false;
                });
          }};
}

// #include "llvm/Analysis/CFG.h"
// #include "llvm/Analysis/DomTreeUpdater.h"
// #include "llvm/Analysis/PostDominators.h"
// #include "llvm/IR/IRBuilder.h"
// #include "llvm/IR/InstIterator.h"
// #include "llvm/IR/InstrTypes.h"
// #include "llvm/IR/Instruction.h"
// #include "llvm/IR/Instructions.h"
// #include "llvm/IR/LLVMContext.h"
// #include "llvm/IR/Module.h"
// #include "llvm/IR/NoFolder.h"
// #include "llvm/IR/PassManager.h"
// #include "llvm/Passes/PassBuilder.h"
// #include "llvm/Passes/PassPlugin.h"
// #include "llvm/Support/raw_ostream.h"
// #include "llvm/Transforms/Utils/BasicBlockUtils.h"

// // only needed for printing
// #include <assert.h>
// #include <iostream>
// #include <bits/stdc++.h>

// using namespace llvm;
// using namespace std;

// namespace {

// struct ModifyBuildCFG : public PassInfoMixin<ModifyBuildCFG> {

//   PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM) {
//     if (F.getName() != "main")
//       return PreservedAnalyses::all();

//     LLVMContext &Ctx = F.getContext();

//     map<BasicBlock*, int> numpaths;
//     map<pair<BasicBlock*, BasicBlock*>, int> val;
//     map<BasicBlock*, vector<BasicBlock*>> adj;

//     ReversePostOrderTraversal<Function *> RPOT1(&F);

//     BasicBlock* entry = &F.getEntryBlock();

//     for (auto *BB : RPOT1) {
//       numpaths[BB] = 0;
//       vector<BasicBlock*> temp;

//       for (BasicBlock *nextBB : successors(BB)) {
//         val[{BB, nextBB}] = 0;
//         temp.push_back(nextBB);
//       }

//       adj[BB] = temp;
//     }

//     reverse(RPOT1.begin(), RPOT1.end());

//     for (auto *BB : RPOT1) {
//       if (adj[BB].size() == 0) {
//         numpaths[BB] = 1;
//       } else {
//         numpaths[BB] = 0;
//         for (auto nextBB : adj[BB]) {
//           val[{BB, nextBB}] = numpaths[BB];
//           numpaths[BB] += numpaths[nextBB];
//         }
//       }
//     }

//     errs() << "\n";
//     for (auto &it : val) {
//       errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
//     }
//     errs() << "\n";
//     for (auto &it : numpaths) {
//       errs() << (it.first)->getName().str() << "   " << it.second << "\n";
//     }
//     errs() << "\n";

//     // Computing spanning tree
//     unordered_map<BasicBlock*, vector<BasicBlock*>> undirected_adj;
//     for (auto *BB : RPOT1) {
//       if (adj[BB].empty()) {
//         undirected_adj[BB].push_back(entry);
//         undirected_adj[entry].push_back(BB);
//       }

//       for (auto neighbour : adj[BB]) {
//         undirected_adj[BB].push_back(neighbour);
//         undirected_adj[neighbour].push_back(BB);
//       }
//     }

//     unordered_map<BasicBlock*, bool> vis;
//     for (auto *BB : RPOT1) {
//       vis[BB] = false;
//     }
//     vis[entry] = true;

//     queue<BasicBlock*> q;
//     q.push(entry);

//     vector<pair<BasicBlock*, BasicBlock*>> spanning_tree;

//     while (!q.empty()) {
//       BasicBlock* curr = q.front();
//       q.pop();

//       for (auto neighbour : undirected_adj[curr]) {
//         if (!vis[neighbour]) {
//           vis[neighbour] = true;
//           spanning_tree.push_back({curr, neighbour});
//           q.push(neighbour);
//         }
//       }
//     }

//     errs() << "Spanning tree:\n";
//     for (auto it : spanning_tree) {
//       errs() << (it.first)->getName().str() << "   " << (it.second)->getName().str() << "\n";
//     }
//     errs() << "\n";

//     // Define and apply the recursive function
//     map<pair<BasicBlock*, BasicBlock*>, int> Increment;

//     computeIncrement(F, adj, spanning_tree, val, Increment);

//     errs() << "Increments:\n";
//     for (auto &inc : Increment) {
//       errs() << inc.first.first->getName().str() << " -> " << inc.first.second->getName().str() << " = " << inc.second << "\n";
//     }

//     return PreservedAnalyses::none();
//   }

//   // Static functions to support DFS
//   static int Dir(pair<BasicBlock*, BasicBlock*> e, pair<BasicBlock*, BasicBlock*> f) {
//     if (e.first == nullptr && e.second == nullptr) {
//       return 1;
//     }
//     if (e.first == f.second || e.second == f.first) {
//       return 1;
//     }
//     return -1;
//   }

//   static void DFS(int events, BasicBlock* v, pair<BasicBlock*, BasicBlock*> e,
//                   map<pair<BasicBlock*, BasicBlock*>, int> &Events,
//                   map<pair<BasicBlock*, BasicBlock*>, int> &Increment,
//                   vector<pair<BasicBlock*, BasicBlock*>> &T,
//                   map<BasicBlock*, vector<BasicBlock*>> &adjList) {

//     for (auto &f : T) {
//       if (f != e && (v == f.second || v == f.first)) {
//         BasicBlock* nextV = (v == f.second) ? f.first : f.second;
//         DFS(Dir(e, f) * events + Events[f], nextV, f, Events, Increment, T, adjList);
//       }
//     }

//     for (auto &adj : adjList[v]) {
//       pair<BasicBlock*, BasicBlock*> f = make_pair(v, adj);
//       if (find(T.begin(), T.end(), f) == T.end() && find(T.begin(), T.end(), make_pair(adj, v)) == T.end()) {
//         Increment[f] += events * Dir(e, f);
//       }
//     }
//   }

//   static void computeIncrement(Function &F,
//                                map<BasicBlock*, vector<BasicBlock*>> &adjList,
//                                vector<pair<BasicBlock*, BasicBlock*>> &T,
//                                map<pair<BasicBlock*, BasicBlock*>, int> &Events,
//                                map<pair<BasicBlock*, BasicBlock*>, int> &Increment) {
//     // Initialize Increment for non-tree edges
//     for (auto &adj : adjList) {
//       for (auto &neigh : adj.second) {
//         pair<BasicBlock*, BasicBlock*> edge = make_pair(adj.first, neigh);
//         if (find(T.begin(), T.end(), edge) == T.end() && find(T.begin(), T.end(), make_pair(neigh, adj.first)) == T.end()) {
//           Increment[edge] = 0;
//         }
//       }
//     }

//     // Start DFS from the root (assuming entry block as the root)
//     BasicBlock* root = &F.getEntryBlock();
//     DFS(0, root, make_pair(nullptr, nullptr), Events, Increment, T, adjList);

//     // Finalize Increment for non-tree edges
//     for (auto &adj : adjList) {
//       for (auto &neigh : adj.second) {
//         pair<BasicBlock*, BasicBlock*> edge = make_pair(adj.first, neigh);
//         if (find(T.begin(), T.end(), edge) == T.end() && find(T.begin(), T.end(), make_pair(neigh, adj.first)) == T.end()) {
//           Increment[edge] += Events[edge];
//         }
//       }
//     }
//   }
// };
// } // namespace

// // Registering the pass
// extern "C" ::llvm::PassPluginLibraryInfo LLVM_ATTRIBUTE_WEAK
// llvmGetPassPluginInfo() {
//   return {LLVM_PLUGIN_API_VERSION, "ModifyBuildCFG", "v0.1",
//           [](PassBuilder &PB) {
//             PB.registerPipelineParsingCallback(
//                 [](StringRef Name, FunctionPassManager &FPM,
//                    ArrayRef<PassBuilder::PipelineElement>) {
//                   if (Name == "numpath") {
//                     FPM.addPass(ModifyBuildCFG());
//                     return true;
//                   }
//                   return false;
//                 });
//           }};
// }
