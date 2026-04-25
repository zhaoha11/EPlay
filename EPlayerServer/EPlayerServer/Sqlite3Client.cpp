#include "Sqlite3Client.h"
#include "Logger.h"
#include <stdlib.h>
int CSqlite3Client::connect(const KeyValue& args)
{
    auto it = args.find("host");
    if (it == args.end())return -1;
    if (m_db != NULL)return -2;
    int ret = sqlite3_open(it->second, &m_db); //it->second=数据库路径 ,负责打开或创建数据库文件。
    if (ret != 0) {
        TRACEE("connect failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -3;
    }
    return 0;
}
int CSqlite3Client::Exec(const Buffer& sql) 
{
    if (m_db == NULL)return -1;
    int ret = sqlite3_exec(m_db, sql, NULL, this, NULL);
    if (ret != SQLITE_OK) {
        TRACEE("sql={%s}", sql);
        TRACEE("Exec failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -2;
    }
    return 0;
}
int CSqlite3Client::Exec(const Buffer& sql, Result& result, const _Table_& table)
{
    char* errmsg = NULL;
    if (m_db == NULL)return -1;
    ExecParam param(this, result, table);//;局部变量因为回调函数会阻塞
    //数据库数据会返回到回调函数的参数中
    int ret = sqlite3_exec(m_db, sql, &CSqlite3Client::ExecCallback, (void*)&param, &errmsg);
    
    if (ret != SQLITE_OK) {
        TRACEE("sql={%s}", sql);
        TRACEE("Exec failed:%d [%s]", ret, errmsg);
        if (errmsg)sqlite3_free(errmsg);
        return -2;
    }
    if (errmsg)sqlite3_free(errmsg);
    return 0;
}
int CSqlite3Client::StartTransaction()
{
    if (m_db == NULL)return -1;
    int ret = sqlite3_exec(m_db, "BEGIN TRANSACTION", 0, 0, NULL);
    if (ret != SQLITE_OK) {
        TRACEE("sql={BEGIN TRANSACTION}");
        TRACEE("BEGIN failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -2;
    }
    return 0;
}
int CSqlite3Client::CommitTransaction()
{
    if (m_db == NULL)return -1;
    int ret = sqlite3_exec(m_db, "COMMIT TRANSACTION", 0, 0, NULL);
    if (ret != SQLITE_OK) {
        TRACEE("sql={COMMIT TRANSACTION}");
        TRACEE("COMMIT failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -2;
    }
    return 0;
}

int CSqlite3Client::RollbackTransaction()
{
    if (m_db == NULL)return -1;
    int ret = sqlite3_exec(m_db, "ROLLBACK TRANSACTION", 0, 0, NULL);
    if (ret != SQLITE_OK) {
        TRACEE("sql={ROLLBACK TRANSACTION}");
        TRACEE("ROLLBACK failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -2;
    }
    return 0;
}

int CSqlite3Client::Close() {
    if (m_db == NULL)return -1;
    int ret = sqlite3_close(m_db);
    if (ret != SQLITE_OK) {
        TRACEE("Close failed:%d [%s]", ret, sqlite3_errmsg(m_db));
        return -2;
    }
    m_db = NULL;
    return 0;
}
bool CSqlite3Client::IsConnected()
{
    return m_db != NULL;
}

int CSqlite3Client::ExecCallback(void* arg, int count, char** values, char** names)
{
    ExecParam* param = (ExecParam*)arg;
    return param->obj->ExecCallback(param->result,param->table,count,values,names);
}
int CSqlite3Client:: ExecCallback(Result& result, const _Table_& table, int count, char** values, char** names)
{
    PTable pTable = table.Copy(); //为当前这一行数据创建一个表结构的副本
    if (pTable == nullptr) {
        TRACEE("table %s error!", (const char*)(Buffer)table);
        return -1;
    }
    for (int i = 0; i < count; i++) { //count是这一行的列数
        Buffer name = names[i];
        auto it = pTable->Fields.find(name);
        if (it == pTable->Fields.end()) {
            TRACEE("table %s error!", (const char*)(Buffer)table);
            return -2;
        }
        if (values[i] != NULL)
            it->second->LoadFromStr(values[i]);// 将字符串数据解析并存入字段对象
    }
    result.push_back(pTable);
    return 0;
 

} 
_sqlite3_table_::_sqlite3_table_(const _sqlite3_table_& table) 
{
    Database = table.Database;
    Name = table.Name;
    for (size_t i = 0; i < table.FieldDefine.size(); i++) {
        PField field = PField(new _sqlite3_field_(*
            (_sqlite3_field_*)table.FieldDefine[i].get()));//采用深拷贝，复制一张表，两张表完全独立
        //.get()→ 取出里面的原始指针：_sqlite3_field_*
        FieldDefine.push_back(field);
        Fields[field->Name] = field;
    }
}
//自动拼接生成标准的 SQLite 建表 SQL 语句。
Buffer _sqlite3_table_::Create() 
{
    // CREATE TABLE IF NOT EXISTS 表全名(列定义, ……);
    //表全名 = 数据库.表名
    Buffer sql = "CREATE TABLE IF NOT EXISTS " + (Buffer)*this + "(\r\n";
    for (size_t i = 0; i < FieldDefine.size(); i++) {
        if (i > 0)sql += ",";
        sql += FieldDefine[i]->Create();
    }
    sql += ");";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}
Buffer _sqlite3_table_::Drop() 
{
    Buffer sql = "DROP TABLE " + (Buffer)*this + ";";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}
Buffer _sqlite3_table_::Insert(const _Table_& values)
{	//INSERT INTO 表全名 (列1,...,列n)
    //VALUES(值1,...,值n);
    Buffer sql = "INSERT INTO " + (Buffer)*this + " (";
    bool isfirst = true;
    for (size_t i = 0; i < values.FieldDefine.size(); i++) {
        if (values.FieldDefine[i]->Condition & SQL_INSERT) {
            if (!isfirst)sql += ",";
            else isfirst = false;
            sql += (Buffer)*values.FieldDefine[i];
        }
    }  
    sql += ") VALUES (";
    isfirst = true;
    for (size_t i = 0; i < values.FieldDefine.size(); i++) {
        if (values.FieldDefine[i]->Condition & SQL_INSERT) {
            if (!isfirst)sql += ",";
            else isfirst = false;
            sql += values.FieldDefine[i]->toSqlStr();//值把不同类型的变量 → 转换成 SQL 能识别的字符串格式
        }
    }
    sql += " );";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}


Buffer _sqlite3_table_::Delete(const _Table_& values) {
    // DELETE FROM 表全名 WHERE 条件=字段名+值
    Buffer sql = "DELETE FROM " + (Buffer)*this + " ";
    Buffer Where = "";
    bool isfirst = true;
    for (size_t i = 0; i < FieldDefine.size(); i++) {
        if (FieldDefine[i]->Condition & SQL_CONDITION) {
            if (!isfirst)Where += " AND ";
            else isfirst = false;
            Where += (Buffer)*FieldDefine[i] + "=" + FieldDefine[i]->toSqlStr();
        }
    }
    if (Where.size() > 0)
        sql += " WHERE " + Where;
    sql += ";";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}
Buffer _sqlite3_table_::Modify(const _Table_& values)
{
    //UPDATE 表全名 SET 列1=值1 , ... , 列n=值n [WHERE 条件];
    Buffer sql = "UPDATE " + (Buffer)*this + " SET ";
    bool isfirst = true;
    for (size_t i = 0; i < values.FieldDefine.size(); i++) {
        if (values.FieldDefine[i]->Condition & SQL_MODIFY) {
            if (!isfirst)sql += ",";
            else isfirst = false;
            sql += (Buffer)*values.FieldDefine[i] + "=" + values.FieldDefine[i]->toSqlStr();
        }
    }
    Buffer Where = "";
    for (size_t i = 0; i < values.FieldDefine.size(); i++) {
        if (values.FieldDefine[i]->Condition & SQL_CONDITION) {
            if (!isfirst)Where += " AND ";
            else isfirst = false;
            Where += (Buffer)*values.FieldDefine[i] + "=" + values.FieldDefine[i]->toSqlStr();
        }
    }
    if (Where.size() > 0)
        sql += " WHERE " + Where;
    sql += " ;";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}
Buffer _sqlite3_table_::Query(const Buffer& condition)
{//SELECT 列名1 ,列名2 ,... ,列名n FROM 表全名;
    Buffer sql = "SELECT ";
    for (size_t i = 0; i < FieldDefine.size(); i++)
    {
        if (i > 0)sql += ',';
        sql += '"' + FieldDefine[i]->Name + "\" ";
    }
    sql += " FROM " + (Buffer)*this + " ";
    if (condition.size() > 0) {
        sql += " WHERE " + condition;
    }
    sql += ";";
    TRACEI("sql = %s", (char*)sql);
    return sql;
}

PTable _sqlite3_table_::Copy() const
{
    return PTable(new _sqlite3_table_(*this));
}
void _sqlite3_table_::ClearFieldUsed()
{
    for (size_t i = 0; i < FieldDefine.size(); i++) {
        FieldDefine[i]->Condition = 0;
    }
}
_sqlite3_table_::operator const Buffer() const
{
    Buffer Head;
    if (Database.size())
        Head = '"' + Database + "\".";
    return Head + '"' + Name + '"';
}

//
_sqlite3_field_::_sqlite3_field_()
    :_Field_() {
    nType = TYPE_NULL;
    Value.Double = 0.0;
}
_sqlite3_field_::_sqlite3_field_(int ntype, const Buffer& name, unsigned attr, const Buffer& type, const Buffer& size, const Buffer& default_, const Buffer& check)
{
    nType = ntype;
    switch (ntype)
    {
    case TYPE_VARCHAR:
    case TYPE_TEXT:
    case TYPE_BLOB:
        Value.String = new Buffer();
        break;
    }

    Name = name;
    Attr = attr;
    Type = type;
    Size = size;
    Default = default_;
    Check = check;
}
_sqlite3_field_::_sqlite3_field_(const _sqlite3_field_& field)
{
    nType = field.nType;
    switch (field.nType)
    {
    case TYPE_VARCHAR:
    case TYPE_TEXT:
    case TYPE_BLOB:
        Value.String = new Buffer();
        *Value.String = *field.Value.String;
        break;
    }

    Name = field.Name;
    Attr = field.Attr;
    Type = field.Type;
    Size = field.Size;
    Default = field.Default;
    Check = field.Check;
}
_sqlite3_field_::~_sqlite3_field_()
{
    switch (nType)
    {
    case TYPE_VARCHAR:
    case TYPE_TEXT:
    case TYPE_BLOB:
        if (Value.String) {
            Buffer* p = Value.String;
            Value.String = NULL;
            delete p;
        }
        break;
    }
}
Buffer _sqlite3_field_::Create() {
    //"名称" 类型 属性
    Buffer sql = '"' + Name + "\" " + Type + " ";
    if (Attr & NOT_NULL) {
        sql += " NOT NULL ";
    }
    if (Attr & DEFAULT) {
        sql += " DEFAULT " + Default + " ";
    }
    if (Attr & UNIQUE) {
        sql += " UNIQUE ";
    }
    if (Attr & PRIMARY_KEY) {
        sql += " PRIMARY KEY ";
    }
    if (Attr & CHECK) {
        sql += " CHECK( " + Check + ") ";
    }
    if (Attr & AUTOINCREMENT) {
        sql += " AUTOINCREMENT ";
    }
    return sql;
}
void _sqlite3_field_::LoadFromStr(const Buffer& str)
{
    switch (nType)
    {
    case TYPE_NULL:
        break;
    case TYPE_BOOL:
    case TYPE_INT:
    case TYPE_DATETIME:
        Value.Integer = atoi(str);
        break;
    case TYPE_REAL:
        Value.Double = atof(str);
        break;
    case TYPE_VARCHAR:
    case TYPE_TEXT:
        *Value.String = str;
        break;
    case TYPE_BLOB:
        *Value.String = Str2Hex(str);
        break;
    default:
        TRACEW("type=%d", nType);
        break;
    }
}
Buffer _sqlite3_field_::toEqualExp() const
{
    Buffer sql = (Buffer)*this + " = ";
    std::stringstream ss;
    switch (nType)
    {
    case TYPE_NULL:
        sql += " NULL ";
        break;
    case TYPE_BOOL:
    case TYPE_INT:
    case TYPE_DATETIME:
        ss << Value.Integer;
        sql += ss.str() + " ";
        break;
    case TYPE_REAL:
        ss << Value.Double;
        sql += ss.str() + " ";
        break;
    case TYPE_VARCHAR:
    case TYPE_TEXT:
    case TYPE_BLOB:
        sql += '"' + *Value.String + "\" ";
        break;
    default:
        TRACEW("type=%d", nType);
        break;
    }
    return sql;
}
Buffer _sqlite3_field_::toSqlStr() const
{
    Buffer sql = "";
    std::stringstream ss;
    switch (nType)
    {
    case TYPE_NULL:
        sql += " NULL ";
        break;
    case TYPE_BOOL:
    case TYPE_INT:
    case TYPE_DATETIME:
        ss << Value.Integer;
        sql += ss.str() + " ";
        break;
    case TYPE_REAL:
        ss << Value.Double;
        sql += ss.str() + " ";
        break;
    case TYPE_VARCHAR:
    case TYPE_TEXT:
    case TYPE_BLOB:
        sql += '"' + *Value.String + "\" ";
        break;
    default:
        TRACEW("type=%d", nType);
        break;
    }
    return sql;
}

_sqlite3_field_::operator const Buffer() const
{
    return '"' + Name + '"';
}
Buffer _sqlite3_field_::Str2Hex(const Buffer& data) const
{
    const char* hex = "0123456789ABCDEF";
    std::stringstream ss;
    for (auto ch : data)
        ss << hex[(unsigned char)ch >> 4] << hex[(unsigned char)ch & 0xF];
    return ss.str();
}
