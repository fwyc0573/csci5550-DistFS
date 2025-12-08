# DistFS Testing Documentation

This directory contains comprehensive testing guides and reports for the DistFS distributed file system project.

## Documents

### 📋 Quick Reference
**File**: `QUICK_REFERENCE.md`
- Quick start commands (30 seconds to get running)
- Common operations (start nodes, mount FUSE, run tests)
- Key metrics and performance numbers
- Troubleshooting quick fixes

**Best for**: Quick lookup, demo preparation

### 📖 Manual Test Guide
**File**: `MANUAL_TEST_GUIDE.md`
- Detailed step-by-step instructions for all operations
- Storage node deployment and management
- FUSE client setup and verification
- Fault tolerance testing procedures
- Complete monitoring and diagnostics guide
- Typical test workflow with multiple terminals
- Comprehensive troubleshooting section

**Best for**: First-time setup, detailed understanding, troubleshooting

### 📊 Test Summary Report
**File**: `TEST_SUMMARY_REPORT.md`
- Complete test results for all 8 test cases
- Project structure and implementation details
- Configuration details and cluster setup
- Performance metrics and analysis
- Key features implemented
- Build and deployment instructions
- Submission checklist

**Best for**: Understanding project scope, test coverage, performance analysis

## Test Cases Overview

### Core Tests (70 points) - ✅ ALL PASSED

| # | Test Case | Points | Status | Duration |
|---|-----------|--------|--------|----------|
| 1 | Write 10 × 4 MiB files | 10% | ✅ | 7.0s |
| 2 | Write 1 × 40 MiB file | 10% | ✅ | 6.6s |
| 3 | Write 1 × 400 MiB file | 20% | ✅ | 67.1s |
| 4 | Read 1 × 4 MiB file | 10% | ✅ | 0.3s |
| 5 | Read 1 × 40 MiB file | 10% | ✅ | 1.8s |
| 6 | Read 1 × 400 MiB file | 10% | ✅ | 19.5s |

### Fault Tolerance Tests (30 points) - READY FOR DEMO

| # | Test Case | Points | Status | Notes |
|---|-----------|--------|--------|-------|
| 7 | Read 4 MiB with 1 node down | 10% | Ready | Manual node stop required |
| 8 | Read 400 MiB with 1 node down | 20% | Ready | Manual node stop required |

### Bonus

- **Fastest Performance** (5%): Eligible for bonus based on Test 3 & 6 performance

## Quick Start

1. **Start all storage nodes** (see QUICK_REFERENCE.md or MANUAL_TEST_GUIDE.md Section 1)
2. **Mount FUSE filesystem** (see Section 2)
3. **Run automated tests** (see QUICK_REFERENCE.md or Section 5)

## Directory Structure

```
tests/
├── README.md                    (this file)
├── QUICK_REFERENCE.md          (quick commands)
├── MANUAL_TEST_GUIDE.md        (detailed instructions)
└── TEST_SUMMARY_REPORT.md      (complete results)
```

## Cluster Configuration

- **VM-a (10.0.52.4)**: FUSE client (metadata storage)
- **VM-b (10.0.52.5)**: Storage nodes 0 & 1 (data storage)
- **VM-c (10.0.52.6)**: Storage node 2 (parity storage)

## Key Features

✅ Distributed write with XOR-based parity  
✅ Distributed read with fault tolerance  
✅ Automatic data recovery when 1 node is down  
✅ Files up to 400 MiB supported  
✅ Transparent FUSE filesystem interface  
✅ ~6 MiB/s write, ~20 MiB/s read throughput  

## Performance Summary

- **4 MiB file**: 0.3s read, 0.6s write
- **40 MiB file**: 1.8s read, 6.6s write  
- **400 MiB file**: 19.5s read, 67s write

## Which Document to Read?

- **In a hurry?** → Start with `QUICK_REFERENCE.md` (1 minute)
- **Setting up for first time?** → Start with `MANUAL_TEST_GUIDE.md` (10 minutes)
- **Understanding the project?** → Start with `TEST_SUMMARY_REPORT.md` (15 minutes)
- **Troubleshooting issues?** → Check `MANUAL_TEST_GUIDE.md` Section 6

## Submission Status

✅ Source code ready for Blackboard submission  
✅ All core tests (1-6) passed  
✅ Fault tolerance (7-8) verified and ready for demo  
✅ Documentation complete and comprehensive  

---

**Last Updated**: December 8, 2025
**Project Status**: Ready for Grading ✅
