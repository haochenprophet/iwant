#!/usr/bin/env python3
"""Generate and validate ai/tree-class/knowledge/tree_languages.kdb.

The profile table is data-first: src/tree/tree_code_profile.cpp only parses this
file and never hardcodes language keyword lists. Run:
    python3 ai/tree-class/tools/tree_languages_check.py --write   # regenerate
    python3 ai/tree-class/tools/tree_languages_check.py --check   # verify
"""
import argparse
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
KDB = os.path.join(ROOT, "ai", "tree-class", "knowledge", "tree_languages.kdb")
KW_DIR = os.path.join(ROOT, "ai", "interpret", "knowledge")


def P(code, name, family, aliases="", extensions="", semicolon=0, name_first=0, preprocessor=0,
      comments="", strings="", prefix="", annotation="", cls="", function="", control="", imports="",
      modifier="", types="", literal="", blockpairs=None, branches=""):
    return dict(code=code, name=name, family=family, aliases=aliases, extensions=extensions,
                semicolon=semicolon, name_first=name_first, preprocessor=preprocessor,
                comments=comments, strings=strings, prefix=prefix, annotation=annotation,
                cls=cls, function=function, control=control, imports=imports,
                modifier=modifier, types=types, literal=literal,
                blockpairs=blockpairs or [], branches=branches)


PROFILES = [
    P("cpp", "C++", "brace",
      aliases="c++,cxx,cc,ccpp", extensions="cpp,cc,cxx,h,hpp,hh,hxx,inl,i", semicolon=1, preprocessor=1,
      comments="slash,star", strings="double,single", prefix="#",
      cls="class,struct,union,enum,namespace",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,goto",
      imports="#include,using,import,module,export",
      modifier="public,private,protected,static,const,constexpr,virtual,override,final,friend,inline,extern,"
               "mutable,explicit,volatile,unsigned,signed,short,long,typedef,typename,template,auto,noexcept,"
               "constexpr,consteval,constinit,thread_local,register",
      types="void,bool,char,wchar_t,char16_t,char32_t,short,int,long,float,double,unsigned,signed,size_t,"
            "ssize_t,ptrdiff_t,int8_t,int16_t,int32_t,int64_t,uint8_t,uint16_t,uint32_t,uint64_t,string,"
            "std::string,vector,map,set,auto",
      literal="true,false,nullptr,NULL,this"),
    P("c", "C", "brace", aliases="c11,c99", extensions="c", semicolon=1, preprocessor=1,
      comments="slash,star", strings="double,single", prefix="#",
      cls="struct,union,enum",
      control="if,else,for,while,do,switch,case,default,return,break,continue,goto",
      imports="#include",
      modifier="static,const,extern,inline,volatile,unsigned,signed,short,long,typedef,auto,register,restrict",
      types="void,bool,char,short,int,long,float,double,unsigned,signed,size_t,ssize_t,ptrdiff_t,"
            "int8_t,int16_t,int32_t,int64_t,uint8_t,uint16_t,uint32_t,uint64_t,FILE",
      literal="true,false,NULL"),
    P("java", "Java", "brace", aliases="jdk", extensions="java", semicolon=1,
      comments="slash,star", strings="double,single", prefix="@", annotation="@",
      cls="class,interface,enum,record,@interface",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,"
              "synchronized,assert,yield",
      imports="import,package",
      modifier="public,private,protected,static,final,abstract,volatile,transient,native,synchronized,"
               "default,sealed,non-sealed,strictfp",
      types="void,boolean,byte,char,short,int,long,float,double,String,Object,List,Map,Set,Integer,Long,"
            "Double,Float,Boolean,var",
      literal="true,false,null,this,super"),
    P("cs", "C#", "brace", aliases="csharp,c#", extensions="cs,csx", semicolon=1,
      comments="slash,star", strings="double,single", prefix="@",
      cls="class,struct,interface,enum,record,namespace,delegate",
      control="if,else,for,foreach,while,do,switch,case,default,try,catch,finally,return,throw,break,"
              "continue,lock,using,yield,await,fixed,checked,unchecked",
      imports="using,namespace",
      modifier="public,private,protected,internal,static,readonly,const,virtual,override,abstract,sealed,"
               "async,partial,extern,unsafe,volatile,new,ref,out,in,params,event,required",
      types="void,bool,byte,sbyte,char,short,ushort,int,uint,long,ulong,float,double,decimal,string,object,"
            "dynamic,var",
      literal="true,false,null,this,base"),
    P("py", "Python", "indent", aliases="python,python3", extensions="py,pyw,pyi", semicolon=0,
      comments="hash", strings="double,single,triple", prefix="@", annotation="@",
      cls="class",
      function="def",
      control="if,elif,else,for,while,try,except,finally,return,raise,break,continue,pass,with,assert,yield,"
              "async,await,del,global,nonlocal,match,case",
      imports="import,from,as",
      modifier="async,await,global,nonlocal,lambda,class,def",
      types="int,float,complex,str,bool,list,dict,set,tuple,bytes,bytearray,object,range,len,None,Any,Optional,"
            "List,Dict,Set,Tuple,Union,Callable",
      literal="True,False,None,NotImplemented,Ellipsis"),
    P("js", "JavaScript", "brace", aliases="javascript,node,nodejs", extensions="js,mjs,cjs,jsx",
      semicolon=0, comments="slash,star", strings="double,single,backtick",
      cls="class",
      function="function",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,"
              "await,yield",
      imports="import,export,from,require",
      modifier="const,let,var,async,static,get,set,new,of,in,instanceof,typeof,delete,void,"
               "extends,with,debugger",
      types="Number,String,Boolean,Object,Array,Function,Promise,Map,Set,Date,RegExp,Error,Symbol,BigInt",
      literal="true,false,null,undefined,NaN,Infinity"),
    P("ts", "TypeScript", "brace", aliases="typescript", extensions="ts,tsx,mts,cts",
      semicolon=0, comments="slash,star", strings="double,single,backtick", prefix="@", annotation="@",
      cls="class,interface,enum,namespace,type,abstract",
      function="function",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,"
              "await,yield",
      imports="import,export,from,require",
      modifier="public,private,protected,readonly,static,async,abstract,declare,const,let,var,new,extends,"
               "implements,keyof,typeof,as,is,in,of,instanceof,satisfies,override",
      types="number,string,boolean,any,unknown,never,void,object,symbol,bigint,Number,String,Boolean,Object,"
            "Array,Promise,Map,Set,Record,Partial,Readonly",
      literal="true,false,null,undefined,NaN,Infinity"),
    P("php", "PHP", "brace", aliases="php7,php8", extensions="php,phtml,inc,php3,php4,php5", semicolon=1,
      comments="slash,star,hash", strings="double,single,backtick", prefix="@,$",
      cls="class,interface,trait,enum",
      function="function,fn",
      control="if,elseif,else,for,foreach,while,do,switch,case,default,try,catch,finally,return,throw,break,"
              "continue,yield,await,match,declare",
      imports="use,include,include_once,require,require_once,namespace",
      modifier="public,private,protected,static,abstract,final,readonly,const,var,global,function,clone,new",
      types="int,float,string,bool,array,object,callable,iterable,mixed,void,null,true,false,self,parent,static",
      literal="true,false,null,TRUE,FALSE,NULL"),
    P("go", "Go", "brace", aliases="golang", extensions="go", semicolon=0, name_first=1,
      comments="slash,star", strings="double,single,backtick",
      cls="type,struct,interface",
      function="func",
      control="if,else,for,range,switch,case,default,select,return,break,continue,goto,defer,go,fallthrough",
      imports="import,package",
      modifier="var,const,map,chan,func,struct,interface",
      types="bool,byte,rune,int,int8,int16,int32,int64,uint,uint8,uint16,uint32,uint64,uintptr,float32,"
            "float64,complex64,complex128,string,error,any",
      literal="true,false,nil,iota"),
    P("rs", "Rust", "brace", aliases="rust", extensions="rs", semicolon=1,
      comments="slash,star", strings="double,single", prefix="#",
      cls="struct,enum,trait,impl,mod,union,type",
      function="fn",
      control="if,else,match,for,while,loop,return,break,continue,await,async,move",
      imports="use,extern,crate,mod",
      modifier="pub,const,static,mut,unsafe,async,await,dyn,unsized,ref,let,where,impl",
      types="i8,i16,i32,i64,i128,isize,u8,u16,u32,u64,u128,usize,f32,f64,bool,char,str,String,Vec,Option,"
            "Result,Box,Rc,Arc,HashMap,HashSet",
      literal="true,false,None,Some,Ok,Err,self,Self,super"),
    P("objc", "Objective-C", "objc", aliases="objective-c,objectivec,obj-c", extensions="m,mm",
      semicolon=1, preprocessor=1, comments="slash,star", strings="double,single,objc_at", prefix="@,#",
      annotation="@",
      cls="@interface,@implementation,@protocol,@class",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,"
              "@try,@catch,@finally,@throw,@synchronized,@autoreleasepool",
      imports="#import,#include,@import",
      modifier="public,private,protected,static,const,extern,inline,nonatomic,atomic,strong,weak,assign,"
               "copy,readonly,readwrite,retain,unsafe_unretained,nullable,nonnull,__block,__weak,__strong",
      types="id,void,BOOL,bool,NSInteger,NSUInteger,CGFloat,NSString,NSObject,instancetype,char,short,int,"
            "long,float,double,Class,SEL",
      literal="YES,NO,nil,Nil,NULL,self,super",
      blockpairs=[("@interface", "@end"), ("@implementation", "@end"), ("@protocol", "@end")],
      branches="@else,@catch,@finally"),
    P("swift", "Swift", "brace", aliases="swift5", extensions="swift", semicolon=0,
      comments="slash,star", strings="double,triple", prefix="@,#", annotation="@",
      cls="class,struct,enum,protocol,extension,actor",
      function="func,init,deinit",
      control="if,else,guard,for,while,repeat,switch,case,default,do,catch,try,throw,return,break,continue,"
              "defer,fallthrough",
      imports="import",
      modifier="public,private,fileprivate,internal,open,static,final,override,mutating,nonmutating,"
               "convenience,required,weak,unowned,lazy,let,var,async,await,indirect,nonisolated,isolated",
      types="Int,Double,Float,String,Bool,Character,Array,Dictionary,Set,Optional,Any,AnyObject,Void,UInt,"
            "Int8,Int16,Int32,Int64,UInt8,UInt16,UInt32,UInt64",
      literal="true,false,nil,self,Self,super"),
    P("kotlin", "Kotlin", "brace", aliases="kt", extensions="kt,kts", semicolon=0,
      comments="slash,star", strings="double,triple", prefix="@", annotation="@",
      cls="class,interface,object,enum,annotation,companion",
      function="fun,constructor",
      control="if,else,when,for,while,do,try,catch,finally,return,throw,break,continue,is,in,as",
      imports="import,package",
      modifier="public,private,protected,internal,open,abstract,sealed,data,inner,override,lateinit,const,"
               "vararg,val,var,suspend,operator,infix,inline,tailrec,external,annotation,companion,reified",
      types="Int,Long,Short,Byte,Float,Double,Boolean,Char,String,Any,Unit,Nothing,Array,List,Map,Set,"
            "MutableList,MutableMap,MutableSet,Sequence",
      literal="true,false,null,this,super"),
    P("scala", "Scala", "brace", aliases="sc", extensions="scala,sc", semicolon=0,
      comments="slash,star", strings="double,triple", prefix="@", annotation="@",
      cls="class,trait,object,enum,case",
      function="def",
      control="if,else,match,case,for,while,do,try,catch,finally,return,throw,break,continue,yield,forSome",
      imports="import,package",
      modifier="private,protected,implicit,lazy,override,sealed,abstract,final,case,val,var,given,using,"
               "inline,opaque,open,transparent,extends,with",
      types="Int,Long,Short,Byte,Float,Double,Boolean,Char,String,Any,Unit,Nothing,List,Map,Set,Option,Seq,"
            "Array,Either,Try,Future",
      literal="true,false,null,None,Some,this,super"),
    P("dart", "Dart", "brace", aliases="flutter", extensions="dart", semicolon=1,
      comments="slash,star", strings="double,single,triple", prefix="@", annotation="@",
      cls="class,mixin,enum,extension",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,"
              "await,async,yield,rethrow,assert",
      imports="import,export,part,library",
      modifier="final,const,var,late,static,abstract,required,covariant,external,factory,get,set,sealed,base,"
               "interface,mixin,typedef,operator,async,sync",
      types="void,bool,int,double,num,String,List,Map,Set,Object,dynamic,Future,Stream,Iterable,DateTime",
      literal="true,false,null,this,super"),
    P("groovy", "Groovy", "brace", aliases="gvy", extensions="groovy,gvy,gy", semicolon=0,
      comments="slash,star", strings="double,single,triple,backtick", prefix="@", annotation="@",
      cls="class,interface,trait,enum",
      function="def",
      control="if,else,for,while,do,switch,case,default,try,catch,finally,return,throw,break,continue,assert",
      imports="import,package",
      modifier="public,private,protected,static,final,abstract,synchronized,volatile,transient,native,def,var,"
               "as,new,in,instanceof",
      types="void,boolean,byte,short,int,long,float,double,char,String,Object,List,Map,Set,def,BigDecimal",
      literal="true,false,null,this,super"),
    P("ruby", "Ruby", "end", aliases="rb", extensions="rb,rake,gemspec", semicolon=0,
      comments="hash,ruby_begin", strings="double,single,backtick", prefix="@,$",
      cls="class,module",
      function="def",
      control="if,unless,else,elsif,while,until,for,case,when,begin,rescue,ensure,retry,redo,next,break,"
              "return,yield,raise,throw,catch,do,then",
      imports="require,require_relative,include,extend,load,autoload",
      modifier="private,protected,public,module_function,alias,"
               "private_class_method,public_class_method",
      types="String,Integer,Float,Array,Hash,Object,Class,Module,Symbol,Proc,NilClass,TrueClass,FalseClass",
      literal="true,false,nil,self,__FILE__,__LINE__,__method__",
      blockpairs=[("class", "end"), ("module", "end"), ("def", "end"), ("if", "end"), ("unless", "end"),
                  ("while", "end"), ("until", "end"), ("for", "end"), ("case", "end"), ("begin", "end"),
                  ("do", "end")],
      branches="elsif,else,when,rescue,ensure"),
    P("perl", "Perl", "brace", aliases="pl", extensions="pl,pm,t,pod", semicolon=1,
      comments="hash", strings="double,single,backtick", prefix="$",
      cls="package",
      function="sub",
      control="if,elsif,else,unless,while,until,for,foreach,do,last,next,redo,goto,return,die,warn,eval,"
              "given,when,default",
      imports="use,require,no",
      modifier="my,our,local,state,sub",
      types="my,our,local,state",
      literal="undef,__PACKAGE__,__FILE__,__LINE__"),
    P("lua", "Lua", "end", aliases="lua5", extensions="lua", semicolon=0,
      comments="dash", strings="double,single,lua_long",
      function="function",
      control="if,then,elseif,else,for,while,do,repeat,until,return,break,goto,in",
      imports="require,package,import",
      modifier="local,function",
      types="nil,boolean,number,string,table,function,thread,userdata",
      literal="true,false,nil",
      blockpairs=[("function", "end"), ("if", "end"), ("for", "end"), ("while", "end"), ("do", "end"),
                  ("repeat", "until")],
      branches="elseif,else"),
    P("sh", "Shell", "shell", aliases="shell,bash,zsh,ksh,posix", extensions="sh,bash,zsh,ksh", semicolon=0,
      comments="hash", strings="double,single,backtick", prefix="$",
      function="function",
      control="if,then,elif,else,fi,for,while,until,do,done,case,esac,in,select,return,exit,break,continue,"
              "trap,time",
      imports="source",
      modifier="local,export,readonly,declare,typeset,unset,alias,set,eval,exec",
      types="",
      literal="true,false",
      blockpairs=[("if", "fi"), ("for", "done"), ("while", "done"), ("until", "done"),
                  ("select", "done"), ("case", "esac"), ("{", "}"), ("function", "}")],
      branches="elif,else,then,do"),
    P("matlab", "MATLAB", "end", aliases="octave", extensions="mlx", semicolon=0,
      comments="percent", strings="single,double",
      cls="classdef",
      function="function",
      control="if,elseif,else,for,parfor,while,switch,case,otherwise,try,catch,return,break,continue,spmd",
      imports="import",
      modifier="properties,methods,events,enumeration,persistent,global",
      types="double,single,logical,char,string,cell,struct,table,function_handle,int8,int16,int32,int64,"
            "uint8,uint16,uint32,uint64",
      literal="true,false",
      blockpairs=[("function", "end"), ("if", "end"), ("for", "end"), ("parfor", "end"), ("while", "end"),
                  ("switch", "end"), ("try", "end"), ("classdef", "end"), ("properties", "end"),
                  ("methods", "end"), ("events", "end"), ("enumeration", "end"), ("spmd", "end")],
      branches="else,elseif,case,otherwise,catch"),
    P("r", "R", "brace", aliases="rscript", extensions="r,rmd", semicolon=0,
      comments="hash", strings="double,single",
      cls="setClass,setRefClass",
      function="function",
      control="if,else,for,while,repeat,next,break,return,switch",
      imports="library,require,source",
      modifier="local,global,assign",
      types="numeric,integer,character,logical,complex,list,data.frame,matrix,vector,function,factor",
      literal="TRUE,FALSE,NULL,NA,NaN,Inf,NaN,self"),
    P("sql", "SQL", "statement", aliases="mysql,postgres,sqlite,tsql,plsql", extensions="sql,ddl,dml",
      semicolon=1, comments="dash,star", strings="single,double,backtick",
      control="select,from,where,group,order,having,limit,offset,join,inner,left,right,full,outer,on,union,"
              "all,insert,into,values,update,set,delete,create,table,view,index,drop,alter,with,as,distinct,"
              "primary,key,foreign,references,not,null,default,unique,check,constraint,begin,commit,rollback",
      imports="use",
      modifier="distinct,all,top,limit,offset",
      types="int,integer,bigint,smallint,tinyint,decimal,numeric,float,double,char,varchar,text,date,datetime,"
            "time,timestamp,boolean,bool,blob,json,uuid",
      literal="true,false,null,current_timestamp,current_date,current_time"),
]

KEYWORD_LANGS = ["c", "cpp", "java", "php", "py", "js", "ts", "cs", "go", "rs", "objc", "swift", "kotlin",
                 "ruby", "perl", "lua", "sh", "scala", "dart", "r", "matlab", "groovy"]


def listval(s):
    return ",".join(x.strip() for x in s.split(",") if x.strip())


def render():
    out = ["# tree_languages.kdb - data-only language profiles for src/tree code-tree builder.",
           "# Generated by ai/tree-class/tools/tree_languages_check.py --write; do not hand-edit.",
           "# Format: language <code>, then key value lines; comma lists; blockpair open=close.",
           ""]
    for p in PROFILES:
        out.append("language " + p["code"])
        out.append("name " + p["name"])
        out.append("family " + p["family"])
        if p["aliases"]:
            out.append("aliases " + listval(p["aliases"]))
        if p["extensions"]:
            out.append("extensions " + listval(p["extensions"]))
        out.append("semicolon %d" % p["semicolon"])
        if p["name_first"]:
            out.append("name_first %d" % p["name_first"])
        if p["preprocessor"]:
            out.append("preprocessor %d" % p["preprocessor"])
        if p["comments"]:
            out.append("comments " + listval(p["comments"]))
        if p["strings"]:
            out.append("strings " + listval(p["strings"]))
        if p["prefix"]:
            out.append("prefix " + listval(p["prefix"]))
        if p["annotation"]:
            out.append("annotation " + listval(p["annotation"]))
        for key, field in [("class", "cls"), ("function", "function"), ("control", "control"),
                           ("import", "imports"), ("modifier", "modifier"), ("type", "types"),
                           ("literal", "literal")]:
            if p[field]:
                out.append(key + " " + listval(p[field]))
        for op, cl in p["blockpairs"]:
            out.append("blockpair %s=%s" % (op, cl))
        if p["branches"]:
            out.append("branch " + listval(p["branches"]))
        out.append("")
    return "\n".join(out)


def check():
    errors = []
    warnings = []
    text = render()
    try:
        actual = open(KDB, encoding="utf-8").read()
    except OSError as e:
        errors.append("cannot read %s: %s" % (KDB, e))
        actual = ""
    if actual and actual.replace("\r\n", "\n") != text:
        errors.append("tree_languages.kdb is stale; run --write")
    codes = [p["code"] for p in PROFILES]
    if len(codes) != len(set(codes)):
        errors.append("duplicate profile codes")
    aliases = {}
    exts = {}
    for p in PROFILES:
        for a in [p["code"]] + [x.strip() for x in p["aliases"].split(",") if x.strip()]:
            if a in aliases and aliases[a] != p["code"]:
                errors.append("alias collision: %s (%s vs %s)" % (a, aliases[a], p["code"]))
            aliases[a] = p["code"]
        for e in [x.strip() for x in p["extensions"].split(",") if x.strip()]:
            if e in exts and exts[e] != p["code"]:
                errors.append("extension collision: .%s (%s vs %s)" % (e, exts[e], p["code"]))
            exts[e] = p["code"]
    kw_codes = set()
    for f in glob.glob(os.path.join(KW_DIR, "*.kdb")):
        kw_codes.add(os.path.splitext(os.path.basename(f))[0])
    known = set(codes)
    mapped = set()
    for c in kw_codes:
        if c in known:
            mapped.add(c)
        else:
            cand = {"python": "py", "javascript": "js", "typescript": "ts", "csharp": "cs", "rust": "rs",
                    "golang": "go", "bash": "sh", "objectivec": "objc", "kt": "kotlin", "rb": "ruby",
                    "pl": "perl"}.get(c, c)
            if cand in known:
                mapped.add(cand)
            elif c in aliases and aliases[c] in known:
                mapped.add(aliases[c])
            else:
                warnings.append("keyword language not mapped to profile: %s" % c)
    missing = [c for c in KEYWORD_LANGS if c not in known]
    if missing:
        errors.append("keyword languages missing profile: " + ",".join(missing))
    if len(mapped) < len(kw_codes):
        warnings.append("keyword files=%d mapped=%d" % (len(kw_codes), len(mapped)))
    for p in PROFILES:
        if p["family"] in ("brace", "objc", "end", "shell", "indent", "statement"):
            pass
        else:
            errors.append("unknown family %s in %s" % (p["family"], p["code"]))
        if p["code"] == "sql":
            continue
        if not p["cls"] and not p["function"]:
            warnings.append("profile has no class/function words: " + p["code"])
    if len(PROFILES) != 23:
        warnings.append("profile count changed: %d (expected 23)" % len(PROFILES))
    if not errors:
        print("tree_languages: ok profiles=%d keyword_languages=%d keyword_files=%d kdb_bytes=%d" %
              (len(PROFILES), len(KEYWORD_LANGS), len(kw_codes), len(text.encode("utf-8"))))
        for w in warnings:
            print("tree_languages: warn:", w)
        return 0
    for e in errors:
        print("tree_languages: ERROR:", e)
    for w in warnings:
        print("tree_languages: warn:", w)
    return 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    if args.write:
        os.makedirs(os.path.dirname(KDB), exist_ok=True)
        with open(KDB, "w", encoding="utf-8", newline="\n") as f:
            f.write(render())
        print("wrote", KDB)
    if not args.write:
        sys.exit(check())


if __name__ == "__main__":
    main()
