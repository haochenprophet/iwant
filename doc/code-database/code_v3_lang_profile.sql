-- code_v3_lang_profile.sql
-- data-driven language profiles for Ccode_tree (P69)
CREATE TABLE IF NOT EXISTS `lang_profile` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `lang` VARCHAR(32) NOT NULL,
  `family` ENUM('brace','indent') NOT NULL DEFAULT 'brace',
  `name_first` TINYINT NOT NULL DEFAULT 0,
  `class_words` VARCHAR(512) NOT NULL DEFAULT '',
  `type_words` VARCHAR(1024) NOT NULL DEFAULT '',
  `control_words` VARCHAR(512) NOT NULL DEFAULT '',
  `modifier_words` VARCHAR(1024) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_lang_profile_lang` (`lang`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO `lang_profile` (`lang`,`family`,`name_first`,`class_words`,`type_words`,`control_words`,`modifier_words`) VALUES
 ('cpp','brace',0,'class,struct,union,enum,namespace','int,char,float,double,long,short,bool,void,unsigned,signed,size_t,string,auto,wchar_t','if,else,for,while,do,switch,case,try,catch','static,inline,virtual,extern,const,volatile,constexpr,explicit,public,private,protected,override,friend,typedef,using,template,typename'),
 ('java','brace',0,'class,interface,enum,record','int,char,float,double,long,short,boolean,void,byte,String,Integer,Double,Float,Object,List,Map','if,else,for,while,do,switch,case,try,catch,finally','public,private,protected,static,final,abstract,synchronized,native,transient,volatile,default'),
 ('python','indent',0,'class','','if,elif,else,for,while,try,except,finally,with',''),
 ('php','brace',0,'class,interface,trait,enum','int,float,string,bool,array,void,mixed,callable,iterable,object,null','if,else,elseif,for,foreach,while,do,switch,case,try,catch,finally','public,private,protected,static,final,abstract,readonly'),
 ('javascript','brace',0,'class','let,const,var,function','if,else,for,while,do,switch,case,try,catch,finally','async,export,default,static,public,private'),
 ('go','brace',1,'type,struct,interface','int,int32,int64,uint,string,bool,float32,float64,byte,rune,error,var,const','if,else,for,switch,case,select,defer,go',''),
 ('rust','brace',0,'struct,enum,trait,impl,mod','let,const,static,i8,i16,i32,i64,u8,u16,u32,u64,f32,f64,bool,String,usize,fn','if,else,for,while,loop,match,try','pub,async,unsafe,extern,mut,ref'),
 ('csharp','brace',0,'class,struct,interface,enum,namespace','int,char,float,double,long,short,bool,void,byte,string,var,object','if,else,for,foreach,while,do,switch,case,try,catch,finally','public,private,protected,internal,static,readonly,override,virtual,abstract,sealed,async')
ON DUPLICATE KEY UPDATE `family`=VALUES(`family`), `name_first`=VALUES(`name_first`),
  `class_words`=VALUES(`class_words`), `type_words`=VALUES(`type_words`),
  `control_words`=VALUES(`control_words`), `modifier_words`=VALUES(`modifier_words`);
