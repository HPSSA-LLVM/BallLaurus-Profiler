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

namespace {

struct BackedgeCFG : public PassInfoMixin<BackedgeCFG> {

  PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM) {
    if (F.getName() != "main")
      return PreservedAnalyses::all();

    LLVMContext &Ctx = F.getContext();

    vector<BasicBlock*> exitBlocks;
    BasicBlock* entry;

    ReversePostOrderTraversal<Function *> RPOT1(&F);

    for (auto *BB : RPOT1)
      {
        if (BB->getName().str() == "entry"){
          entry = BB;
        }
        
        if(succ_empty(BB)){
            exitBlocks.push_back(BB);
        }

      }

      //Creating a new exit block
      BasicBlock *newExitBlock = BasicBlock::Create(Ctx, "new_exit", &F);

      //Collecting all existing exit blocks, removing the terminator and directing a branch to the new exit block
      for (BasicBlock *exitBB : exitBlocks) {
        exitBB->getTerminator()->eraseFromParent();

        IRBuilder<> builder(exitBB);
        builder.CreateBr(newExitBlock);
      }

      IRBuilder<> builder(newExitBlock);

      if(F.getReturnType()->isVoidTy()){
        builder.CreateRetVoid();
      }
      else{
        builder.CreateRet(Constant::getNullValue(F.getReturnType()));
      }



      //Obtaining the vector of backedges from external function

      Graph g;
      vector<pair<BasicBlock*, BasicBlock*>> backEdges = g.dfs(F);

      errs() << "Back-edges :" <<"\n";

      for(auto it: backEdges){
        errs() << it.first->getName().str() << "  " << it.second->getName().str() << "\n";
      }

      errs() << "\n";
      errs() << "\n";

      

      // The adjecency list is designed to store multiple edges between same basic blocks.
      // The next neighbour can be repeated for any particular basic block.
      // This adjacency list doesn't contain back-edges(loop back-edge).
      // This adjacency list contains dummy edges from targets of back-edge to entry block and from source of back-edge to exit block.


      map<BasicBlock*, vector<BasicBlock*>> adj1;

      ReversePostOrderTraversal<Function *> RPOT2(&F);

      for(auto* BB: RPOT2){
        vector<BasicBlock*> temp;
        for(BasicBlock* succ : successors(BB)){
          temp.push_back(succ);
        }
        adj1[BB] = temp;
      }


      //Removing the back-edges

      for(auto it : backEdges){
        BasicBlock* src = it.first;
        BasicBlock* tgt = it.second;

        adj1[src].erase(find(adj1[src].begin(), adj1[src].end(), tgt));
      }

      //Adding dummy edges

      unordered_set<BasicBlock*> src;
      unordered_set<BasicBlock*> tgt;

      for(auto it : backEdges){
        src.insert(it.first);
        tgt.insert(it.second);
      }

      for(auto it : src){
        adj1[it].push_back(newExitBlock);
      }
      for(auto it : tgt){
        adj1[entry].push_back(it);
      }



      for(auto &it : adj1){
        errs() << it.first->getName().str() << "\n";

        for(BasicBlock* BB : it.second){
          errs() << BB->getName().str() << "\n";
        }
        errs() <<"\n\n";
      }


      // Computing Numpaths for basicblocks, Val for edges

      map<BasicBlock*, int> numpaths;
      map<BasicBlock*, vector<pair<BasicBlock*, int>>> val;

      for(auto &it : adj1){
        for(BasicBlock* BB : it.second){
          val[it.first].push_back({BB, 0});
        }
      }

      reverse(RPOT2.begin(), RPOT2.end());

      for(auto* BB : RPOT2){
        if(adj1[BB].empty()){
          numpaths[BB] = 1;
        }
        else{
          numpaths[BB] = 0;

          for(int i=0; i<adj1[BB].size(); i++){
            val[BB][i].second = numpaths[BB];
            numpaths[BB] = numpaths[BB] + numpaths[adj1[BB][i]];
          }
        }
      }

      if(adj1[newExitBlock].empty()){
        errs() << "helloworld";
      }
      errs() << adj1[newExitBlock].empty() << "\n";


      for(auto *BB : RPOT2){
        errs() << BB->getName().str() <<"\n";
        for(int i=0; i<val[BB].size(); i++){
          errs() << val[BB][i].first->getName().str() <<"   "<<val[BB][i].second<<"\n";
        }
        errs() << "\n";
      }

      // for(auto &it:numpaths){
      //   errs() << it.first->getName().str() << "  " << it.second <<"\n";
      // }

      errs() <<"\n";













      


      







    

    
    
        

    

    return PreservedAnalyses::none();
  }


  class Graph{

    public:
        
      int time = 0;
      map<BasicBlock*, bool> vis;
      map<BasicBlock*, int> startTime;
      map<BasicBlock*, int> endTime;

      vector<pair<BasicBlock*, BasicBlock*>> backEdges;

      vector<pair<BasicBlock*, BasicBlock*>> dfs(Function &F){

        ReversePostOrderTraversal<Function *> RPOT(&F);
        
        for(auto *BB : RPOT){
          //errs() << BB->getName().str() << "\n";
          vis[BB] = false;
          startTime[BB] = 0;
          endTime[BB] = 0;
        }

        for(auto* BB : RPOT){
          if(!vis[BB]){
            traverse_dfs(BB);
          }
        }

        // for(auto *BB : RPOT){
        //   errs() << BB->getName().str() << "\n";
        //   errs() << startTime[BB] << "  ";
        //   errs() << endTime[BB] << "\n";
        // }

        for(auto* BB : RPOT){
          for(BasicBlock* succ : successors(BB)){
            if(startTime[BB] > startTime[succ] && endTime[BB] < endTime[succ]){
              backEdges.push_back({BB, succ});
            }
          }
        }


        return backEdges;

        
      } 



      void traverse_dfs(BasicBlock* BB){
        vis[BB] = true;
        startTime[BB] = time;
        time++;

        for(BasicBlock* succ : successors(BB)){

          if(!vis[succ]){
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
llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "BackedgeCFG", "v0.1",
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "back-edge") {
                    FPM.addPass(BackedgeCFG());
                    return true;
                  }
                  return false;
                });
          }};
}
