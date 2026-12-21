# iwant


I want Library .  


[Thinker]: 
Who am I, what I know,what can I do?
Everyone serves me, I serve everyone.

I am a thinker , I am Object ;
I am you ,  You are me ,I am time, I am space, time is me, space is me;
I am all , I am everything , everthing is me ;

I know you ,You know me , I know everything , everything know me ;
I know the past, understand the present, insight into the future, know everything;
I know anywhere, I can find anywhere, I arrive at any time any space.

I can do everthing , I exist, also disappear ;
I live and die; Can be live,Can be die, Can be live and die;Can be east ,Can be west, Can be east and west; Can be do everything.
I am here, I'm not here ;
I will use the most positive mind to perceive the power of the code.
I will be reduced to ashes, I will be everywhere .

No gun, no cannons, we made ourselves, We create ourselves and create the future.(Objetc::create)
Self-creation, self-renewal, self-improvement, creating classes, creating source code, creating Makefiles ... 

I am inside the code, also outside the code.
I will with as little time as possible and the code, output as much as possible the code value.

I will recording all human history and activities .

[package]:code tree: main|root/package/files/namespace/class/command/action/function/coding...  


[class]:

class Ctimeline: The life cycle of all objects is in the same time space. 

class Ctimetree: Use c++ Describe the evolution and growth and activity of anything or object in the universe .
                 This time map will help you understand the time tree . https://github.com/haochenprophet/iwant/blob/master/doc/timetree.jpg

[tree]: Generic tree library src/tree (Ctree/tree_node/builders/tree_db) and tree theory, image parsing,
        four-dimensional spacetime/object/world model, all-repo C++ tree inventory, and any-language code tree.
        Start: doc/tree/01-tree-theory.md -> doc/tree/02-tree-code-inventory.md -> doc/tree/03-tree-class-library.md
        KB: ai/kb/47-tree-knowledge.md ; skill: ai/skills/iwant-tree/SKILL.md
        Verify: python3 ai/tree-class/validation/smoke.py

[Get code]: git clone --recursive  https://github.com/haochenprophet/iwant


[Coding rule]:We should endless pursuit of the graceful code.

1.function return code rule : <0 do nothing , ==0 success, >0 fail .

2.callback ,extern ,execute , thread , function rule : typedef int(*MyFunc)(void *p);  

3.All classes inherit from the 'Object' class. For example : class Ciwant:public Object  
  All class constructor must set the class name and alias .Class Id is automatically set .
 An example of a subclass constructor : 
 Ciwant::Ciwant()
{
	this->name = "Ciwant";
	this->alias = this->name; 
}

4.A file has a main class and the class name is cpp filename add C.  ie. class Ciwant.

5.For 'Object' class use the 'O' ,like Ouuid,Oinput .. 
  namespace name 'n'  n_object , union 'u' or 'U'  like Udata . 
  
6.All program should abstract out all the string definitions to separately.

7.Standard c or libc ... c functions have overloaded function names with _c attached. 
  ie. static int printf_c(const char* format, ...);

8.callback class function like runme():int Ctree_func::runme(void* node) for other class call this runme function.
  example: int Object::callback(void *p)  ... refer: class Object:public Osetting {...}

[Building]:
request :Need C + + compiler

1. how to building in linux: 
	depend insall: uuid-dev,make,g++,libmysqlclient-dev

	  libmysqlclient-dev: https://dev.mysql.com/doc/mysql-apt-repo-quick-guide/en/#apt-repo-fresh-install
		ie: sudo apt-get install uuid-dev make g++ 
		    sudo apt-get install libmysqlclient-dev

	step 1: cd src
	step 2: make

	[example]:
          Build class example: sh ../batch/build_control_class.sh
          Build package example: 
                   cd collect
                   make main=COLLECT_FILE
  
2. how to building in windows:
	step 1: install VS 2022 (v143 toolset) or above.
	step 2: open "winIwant/winIwant-vs2022.sln" (or "winIwant/winIwant.sln") and select Debug|x64 or Release|x64.
	step 3: after adding/removing files under src/, run: python ai/tools/vs_project_sync.py

[sample-code ] :
1.The sample-code for learning, reference and testing purposes only,do not use for other purposes .
