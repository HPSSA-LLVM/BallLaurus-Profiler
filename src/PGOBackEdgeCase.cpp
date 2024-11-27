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

  struct BackedgeCFG : public PassInfoMixin<BackedgeCFG>
  {

    PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM)
    {
      if (F.getName() != "main")
        return PreservedAnalyses::all();

      LLVMContext &Ctx = F.getContext();

      vector<BasicBlock *> exitBlocks;
      BasicBlock *entry;

      ReversePostOrderTraversal<Function *> RPOT1(&F);

      for (auto *BB : RPOT1)
      {
        if (BB->getName().str() == "entry")
        {
          entry = BB;
        }

        if (succ_empty(BB))
        {
          exitBlocks.push_back(BB);
        }
      }

      // Creating a new exit block
      BasicBlock *newExitBlock = BasicBlock::Create(Ctx, "new_exit", &F);

      // Collecting all existing exit blocks, removing the terminator and directing a branch to the new exit block
      for (BasicBlock *exitBB : exitBlocks)
      {
        exitBB->getTerminator()->eraseFromParent();

        IRBuilder<> builder(exitBB);
        builder.CreateBr(newExitBlock);
      }

      IRBuilder<> builder(newExitBlock);

      if (F.getReturnType()->isVoidTy())
      {
        builder.CreateRetVoid();
      }
      else
      {
        builder.CreateRet(Constant::getNullValue(F.getReturnType()));
      }

      // Obtaining the vector of backedges from external function

      Graph g;
      vector<pair<BasicBlock *, BasicBlock *>> backEdges = g.dfs(F);

      errs() << "Back-edges :" << "\n";

      for (auto it : backEdges)
      {
        errs() << it.first->getName().str() << "  " << it.second->getName().str() << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      // The adjecency list is designed to store multiple edges between same basic blocks.
      // The next neighbour can be repeated for any particular basic block.
      // This adjacency list doesn't contain back-edges(loop back-edge).
      // This adjacency list contains dummy edges from targets of back-edge to entry block and from source of back-edge to exit block.

      map<BasicBlock *, vector<BasicBlock *>> adj1;

      ReversePostOrderTraversal<Function *> RPOT2(&F);

      for (auto *BB : RPOT2)
      {
        vector<BasicBlock *> temp;
        for (BasicBlock *succ : successors(BB))
        {
          temp.push_back(succ);
        }
        adj1[BB] = temp;
      }

      // Removing the back-edges

      for (auto it : backEdges)
      {
        BasicBlock *src = it.first;
        BasicBlock *tgt = it.second;

        adj1[src].erase(find(adj1[src].begin(), adj1[src].end(), tgt));
      }

      // Adding dummy edges

      unordered_set<BasicBlock *> src;
      unordered_set<BasicBlock *> tgt;

      for (auto it : backEdges)
      {
        src.insert(it.first);
        tgt.insert(it.second);
      }

      for (auto it : src)
      {
        adj1[it].push_back(newExitBlock);
      }
      for (auto it : tgt)
      {
        adj1[entry].push_back(it);
      }

      for (auto &it : adj1)
      {
        errs() << it.first->getName().str() << "\n";

        for (BasicBlock *BB : it.second)
        {
          errs() << BB->getName().str() << "\n";
        }
        errs() << "\n\n";
      }

      // Computing Numpaths for basicblocks, Val for edges
      // Val contains edge pairs in correct directions

      map<BasicBlock *, int> numpaths;
      map<BasicBlock *, vector<pair<BasicBlock *, int>>> val;

      for (auto &it : adj1)
      {
        for (BasicBlock *BB : it.second)
        {
          val[it.first].push_back({BB, 0});
        }
      }

      reverse(RPOT2.begin(), RPOT2.end());

      for (auto *BB : RPOT2)
      {
        if (adj1[BB].empty())
        {
          numpaths[BB] = 1;
        }
        else
        {
          numpaths[BB] = 0;

          for (int i = 0; i < adj1[BB].size(); i++)
          {
            val[BB][i].second = numpaths[BB];
            numpaths[BB] = numpaths[BB] + numpaths[adj1[BB][i]];
          }
        }
      }

      if (adj1[newExitBlock].empty())
      {
        errs() << "helloworld";
      }
      errs() << adj1[newExitBlock].empty() << "\n";

      for (auto *BB : RPOT2)
      {
        errs() << BB->getName().str() << "\n";
        for (int i = 0; i < val[BB].size(); i++)
        {
          errs() << val[BB][i].first->getName().str() << "   " << val[BB][i].second << "\n";
        }
        errs() << "\n";
      }

      for (auto &it : numpaths)
      {
        errs() << it.first->getName().str() << "  " << it.second << "\n";
      }

      errs() << "\n";

      // Computing minimum spanning tree
      // Adj2 is undirected adjacency list, contains dummy edges, back-edge from new exit block to entry block

      unordered_map<BasicBlock *, vector<BasicBlock *>> undirected_adj;
      // might contain same neighbour multiple times

      // Now adj1 contains back-edge from new exit block to entry block, all dummy edges
      adj1[newExitBlock].push_back(entry);
      val[newExitBlock].push_back({entry, 0});

      for (auto *BB : RPOT2)
      {
        int n = adj1[BB].size();

        for (int i = 0; i < n; i++)
        {
          undirected_adj[BB].push_back(adj1[BB][i]);
          undirected_adj[adj1[BB][i]].push_back(BB);
        }
      }

      unordered_map<BasicBlock *, bool> vis;
      for (auto *BB : RPOT2)
      {
        vis[BB] = false;
      }

      // will have to make sure that back-edge (new exit block -> entry block) and dummy edges are part of spanning tree
      // so that they don't become chord edges (which require instrumentation)

      vector<pair<BasicBlock *, BasicBlock *>> spanning_tree;
      queue<BasicBlock *> q;

      spanning_tree.push_back({newExitBlock, entry});

      vis[entry] = true;
      vis[newExitBlock] = true;
      q.push(entry);
      q.push(newExitBlock);

      for (auto it : tgt)
      {
        spanning_tree.push_back({entry, it});
        q.push(it);
        vis[it] = true;
      }

      for (auto it : src)
      {
        spanning_tree.push_back({it, newExitBlock});
        q.push(it);
        vis[it] = true;
      }

      while (!q.empty())
      {
        BasicBlock *curr = q.front();
        q.pop();

        for (auto neighbour : undirected_adj[curr])
        {
          if (!vis[neighbour])
          {
            q.push(neighbour);
            vis[neighbour] = true;
            spanning_tree.push_back({curr, neighbour});
          }
        }
      }

      // Restructuring the pairs in spanning tree in accordance with the direction of edge

      for (int i = 0; i < spanning_tree.size(); i++)
      {

        BasicBlock *BB1 = spanning_tree[i].first;
        BasicBlock *BB2 = spanning_tree[i].second;

        bool flag = false;

        for (BasicBlock *nextBB : adj1[BB1])
        {
          if (nextBB == BB2)
          {
            flag = true;
            break;
          }
        }

        if (!flag)
        {
          spanning_tree[i] = {BB2, BB1};
        }
      }

      errs() << "Spanning tree after restructuring :" << "\n";
      errs() << "\n";

      for (auto it : spanning_tree)
      {
        errs() << (it.first)->getName().str() << "   " << (it.second)->getName().str() << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      // Computing Inc(e) for all chord edges
      map<pair<BasicBlock *, BasicBlock *>, int> Inc;

      vector<pair<BasicBlock *, BasicBlock *>> doubleEdge;

      for (auto *BB : RPOT2)
      {
        int n = adj1[BB].size();

        for (int i = 0; i < n; i++)
        {
          if (Inc.find({BB, adj1[BB][i]}) != Inc.end())
          {
            doubleEdge.push_back({BB, adj1[BB][i]});
          }
          Inc[{BB, adj1[BB][i]}] = 0;
        }
      }

      for (auto it : spanning_tree)
      {
        Inc.erase(it);
      }

      for (auto it : doubleEdge)
      {
        Inc[it] = 0;
      }

      errs() << "Initial state of Inc(e)" << "\n";
      errs() << "\n";

      for (auto &it : Inc)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      // We need 2 additional data structure storing edge values of spanning tree and chord edges

      map<pair<BasicBlock *, BasicBlock *>, int> spanning_tree_val;
      map<pair<BasicBlock *, BasicBlock *>, int> chord_edge_val;

      for (auto &it : Inc)
      {
        BasicBlock *BB1 = it.first.first;
        BasicBlock *BB2 = it.first.second;

        bool found = false;

        for (int i = 0; i < val[BB1].size(); i++)
        {

          if (val[BB1][i].first == BB2 && !found)
          {
            chord_edge_val[{BB1, BB2}] = val[BB1][i].second;
            found = true;
          }
          else
          {
            spanning_tree_val[{BB1, val[BB1][i].first}] = val[BB1][i].second;
          }
        }
      }

      // Applying Bal94 algorithm to compute increment of chord edges.

      DFS(0, entry, {NULL, NULL}, spanning_tree_val, Inc, spanning_tree);

      for (auto &it : Inc)
      {
        Inc[it.first] += chord_edge_val[it.first];
      }

      errs() << "Final state of Inc(e)" << "\n";
      errs() << "\n";

      for (auto &it : Inc)
      {
        errs() << (it.first).first->getName().str() << "    " << (it.first).second->getName().str() << "    " << (it.second) << "\n";
      }

      errs() << "\n";
      errs() << "\n";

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
        map<pair<BasicBlock *, BasicBlock *>, int> &spanning_tree_val,
        map<pair<BasicBlock *, BasicBlock *>, int> &Inc,
        vector<pair<BasicBlock *, BasicBlock *>> &spanning_tree)
    {

      for (auto f : spanning_tree)
      {
        if ((e != f) && v == f.second)
        {
          DFS(Dir(e, f) * events + spanning_tree_val[f], f.first, f, spanning_tree_val, Inc, spanning_tree);
        }
      }

      for (auto f : spanning_tree)
      {
        if ((e != f) && v == f.first)
        {
          DFS(Dir(e, f) * events + spanning_tree_val[f], f.second, f, spanning_tree_val, Inc, spanning_tree);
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

    class Graph
    {

    public:
      int time = 0;
      map<BasicBlock *, bool> vis;
      map<BasicBlock *, int> startTime;
      map<BasicBlock *, int> endTime;

      vector<pair<BasicBlock *, BasicBlock *>> backEdges;

      vector<pair<BasicBlock *, BasicBlock *>> dfs(Function &F)
      {

        ReversePostOrderTraversal<Function *> RPOT(&F);

        for (auto *BB : RPOT)
        {
          // errs() << BB->getName().str() << "\n";
          vis[BB] = false;
          startTime[BB] = 0;
          endTime[BB] = 0;
        }

        for (auto *BB : RPOT)
        {
          if (!vis[BB])
          {
            traverse_dfs(BB);
          }
        }

        // for(auto *BB : RPOT){
        //   errs() << BB->getName().str() << "\n";
        //   errs() << startTime[BB] << "  ";
        //   errs() << endTime[BB] << "\n";
        // }

        for (auto *BB : RPOT)
        {
          for (BasicBlock *succ : successors(BB))
          {
            if (startTime[BB] > startTime[succ] && endTime[BB] < endTime[succ])
            {
              backEdges.push_back({BB, succ});
            }
          }
        }

        return backEdges;
      }

      void traverse_dfs(BasicBlock *BB)
      {
        vis[BB] = true;
        startTime[BB] = time;
        time++;

        for (BasicBlock *succ : successors(BB))
        {

          if (!vis[succ])
          {
            traverse_dfs(succ);
          }
        }

        endTime[BB] = time;
        time++;
      }
    };
  };
} // namespace

// Registering the pass
extern "C" ::llvm::PassPluginLibraryInfo LLVM_ATTRIBUTE_WEAK
llvmGetPassPluginInfo()
{
  return {LLVM_PLUGIN_API_VERSION, "BackedgeCFG", "v0.1",
          [](PassBuilder &PB)
          {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>)
                {
                  if (Name == "back-edge")
                  {
                    FPM.addPass(BackedgeCFG());
                    return true;
                  }
                  return false;
                });
          }};
}
