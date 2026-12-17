import os,sys,unreal
sys.path.insert(0,os.path.dirname(__file__))
os.environ['CH_TRACK_REBUILD']='1'
os.environ['CH_LEVEL_TRACK_RUNNING']='1'
import build_level_track as b
b.build_in_unreal('track_01')
unreal.log_warning('VALLEY BUILD END')
