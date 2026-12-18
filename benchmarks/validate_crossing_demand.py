#!/usr/bin/env python3
import run_crossing_demand as demand
import validate_crossing_adaptive as validator

if __name__=='__main__':
    demand.configure()
    validator.main()
