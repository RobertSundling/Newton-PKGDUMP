// ======================================================================
//  PKGDUMP - Dumps the contents of Newton Packages
// ======================================================================
//  Created: 03/04/1998
//  Revised: 03/25/2001
//   Author: Robert J. Sundling
// ======================================================================
//  Copyright (c) Robert J. Sundling.  This document is protected under
//  the copyright laws of the United States of America and foreign
//  countries.  All Rights Reserved.  This document is a CONFIDENTIAL,
//  unpublished work of authorship created in 1998. IT CONTAINS TRADE
//  SECRETS WHICH ARE THE PROPERTY OF ROBERT J. SUNDLING.  All USE,
//  DISCLOSURE, and/or REPRODUCTION not specifically authorized by
//  Robert J. Sundling IS PROHIBITED.
// ======================================================================

// ======================================================================
//  Tab size: 3
// ======================================================================

// ======================================================================
//  HEADER FILES
// ======================================================================

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ======================================================================
//  FUNCTION PROTOTYPES (static)
// ======================================================================

static void ParseArgs(int _argc, char *_argv[]);
static void SuggestExtension(char *base, const char *ext);
static int	GetOpt();
static void Banner();
static void Help();
static void ReadNewtonScript(int start, int end);
static void UnicodeToAscii(char *s, int len);
static void PrintUnicodeString(char *s, int len);
static void HexDump(int start, int end, const char *title, int indent);
static bool IsBigEndian();

// ======================================================================
//  GLOBAL VARIABLES
// ======================================================================

char *Package;
int	PackageLen;
bool	isBigEndian = IsBigEndian();

// ======================================================================
//  CLASSES/TYPEDEFS/ENUMS/STRUCTS (static)
// ======================================================================

typedef unsigned int	  uint;
typedef unsigned short ushort;

// Newton types

#pragma pack(1)

class UShort
{
	unsigned short value;

public:
	operator unsigned short int()
	{
		unsigned int v;

		if (isBigEndian)
		{
			v = value;
		}
		else
		{
			v = (value & 0x00FF) << 8;
			v += (value & 0xFF00) >> 8;
		}

		return v;
	}
};

class ULong
{
	unsigned int value;

public:
	operator unsigned int()
	{
		unsigned int v;

		if (isBigEndian)
		{
			v = value;
		}
		else
		{
			v = (value & 0x000000FF) << 24;
			v += (value & 0x0000FF00) << 8;
			v += (value & 0x00FF0000) >> 8;
			v += (value & 0xFF000000) >> 24;
		}

		return v;
	}
};

struct InfoRef : public ULong
{
	unsigned int offset()
	{
		return ((operator unsigned int()) & 0xFFFF0000) >> 16;
	}

	unsigned int length()
	{
		return (operator unsigned int()) & 0xFFFF;
	}
};

struct Date : public ULong
{
	const char *display()
	{
		// Newton dates are referenced from midnight, January 4, 1904.
		time_t t = (int)((operator unsigned int()) - (uint)2082585600u);

		if (t < 0)
		{
			return "(Invalid)\n";
		}
		else
		{
			return ctime(&t);
		}
	}
};

typedef unsigned char Byte;

const unsigned int kAutoRemoveFlag				= 0x80000000;
const unsigned int kCopyProtectFlag				= 0x40000000;
const unsigned int kNoCompressionFlag			= 0x10000000;
const unsigned int kRelocationFlag				= 0x04000000;
const unsigned int kUseFasterCompressionFlag = 0x02000000;

struct PackageDirectory
{
	Byte	  signature[8];
	ULong	  reserved1;
	ULong	  flags;
	ULong	  version;
	InfoRef copyright;
	InfoRef name;
	ULong	  size;
	Date	  creationDate;
	ULong	  reserved2;
	ULong	  reserved3;
	ULong	  directorySize;
	ULong	  numParts;

	void Dump()
	{
		int i;

		printf("\n=================\n");
		printf(" Package Header:\n");
		printf("=================\n");

		printf("[Signature     ]: ");
		for (i = 0; i < 8; i++)
			printf("%c", signature[i]);
		printf("\n");

		printf("[Flags         ]: ");
		if ((uint)flags & kAutoRemoveFlag)
			printf("AutoRemove ");
		if ((uint)flags & kCopyProtectFlag)
			printf("CopyProtect ");
		if ((uint)flags & kNoCompressionFlag)
			printf("NoCompression ");
		if ((uint)flags & kRelocationFlag)
			printf("Relocation ");
		if ((uint)flags & kUseFasterCompressionFlag)
			printf("UseFasterCompression ");
		printf("\n");

		printf("[Version       ]: %d\n", (uint)version);
		printf("[Size          ]: %u bytes\n", (uint)size);
		printf("[Creation Date ]: %s", creationDate.display());
		printf("[Directory Size]: %u bytes\n", (uint)directorySize);
		printf("[Num Parts     ]: %u\n", (uint)numParts);
	};
};

const unsigned int pkProtocolPart	= 0x00000000;
const unsigned int pkNOSPart			= 0x00000001;
const unsigned int pkRawPart			= 0x00000002;
const unsigned int pkAutoLoadFlag	= 0x00000010;
const unsigned int pkAutoRemoveFlag = 0x00000020;
const unsigned int pkNotifyFlag		= 0x00000080;
const unsigned int pkAutoCopyFlag	= 0x00000100;

struct PartEntry
{
	ULong	  offset;
	ULong	  size;
	ULong	  size2;
	ULong	  type;
	ULong	  reserved1;
	ULong	  flags;
	InfoRef info;
	ULong	  reserved2;

	void Dump(int index, int start)
	{
		printf("\n===============\n");
		printf(" Part %d Entry:\n", index);
		printf("===============\n");
		printf("[Offset        ]: %d (%Xh)\n", (uint)offset, (uint)offset);
		printf("[Size          ]: %d\n", (uint)size);
		printf("[Size2         ]: %d\n", (uint)size2);
		printf("[Type          ]: %Xh ('%c%c%c%c')\n", (uint)type,
				 (uint)type >> 24, (uint)type >> 16, (uint)type >> 8, (uint)type);
		printf("[Flags         ]: ");
		if ((uint)flags & pkNOSPart)
			printf("NOSPart ");
		if ((uint)flags & pkRawPart)
			printf("RawPart ");
		if ((uint)flags & pkAutoLoadFlag)
			printf("AutoLoad ");
		if ((uint)flags & pkAutoRemoveFlag)
			printf("AutoRemove ");
		if ((uint)flags & pkNotifyFlag)
			printf("Notify ");
		if ((uint)flags & pkAutoCopyFlag)
			printf("AutoCopy ");
		printf("\n");
		printf("[Info          ]: offset %d (%Xh), length %d (%Xh)\n\n",
				 info.offset(), info.offset(), info.length(), info.length());

		HexDump(start + info.offset(), start + info.offset() + info.length(),
				  "Info", 0);
		printf("\n");
	};
};

struct RelocationHeader
{
	ULong reserved;
	ULong relocationSize;
	ULong pageSize;
	ULong numEntries;
	ULong baseAddress;
};

const unsigned int okObjSlotted = 0x01;
const unsigned int okObjFrame	  = 0x02;
const unsigned int okObjNormal  = 0x40;

const unsigned int kSymbolClass = 0x55552;

enum RefType
{
	Integer		 = 0,
	Pointer		 = 1,
	Character	 = 10,
	Special		 = 2,
	MagicPointer = 3
};

class StrongCast;

class Ref
{
public:
	ULong value;

	RefType type()
	{
		RefType t = (RefType)(((uint)value) & 0x03);

		if (t == Special)
		{
			if (((uint)value & 12) == 8)
			{
				t = Character;
			}
		}

		return t;
	}

	const char *typeName()
	{
		switch (type())
		{
		case Integer:
			return "Integer";
		case Pointer:
			return "Pointer";
		case Character:
			return "Character";
		case Special:
			return "b";
		case MagicPointer:
			return "MagicPointer";
		}

		return "Unknown";
	}

	operator int()
	{
		if (type() == Integer)
		{
			return ((int)value) >> 2;
		}
		else
		{
			throw;
			return 0;
		}
	}

	StrongCast *pointer()
	{
		if (type() == Pointer)
		{
			return (StrongCast *)&Package[((uint)value) - 1];
		}
		else
		{
			if ((uint)value == 2)
			{
				return 0;
			}
		}

		throw;
		return 0;
	}

	unsigned int character()
	{
		if (type() == Character)
		{
			return (((uint)value) >> 4);
		}
		else
		{
			throw;
			return 0;
		}
	}

	unsigned int special()
	{
		if (type() == Special)
		{
			return (uint)value;
		}
		else
		{
			throw;
			return 0;
		}
	}

	unsigned int magicIndex()
	{
		if (type() == MagicPointer)
		{
			return ((unsigned int)value >> 2) & 0xFFF;
		}
		else
		{
			throw;
			return 0;
		}
	}

	unsigned int magicTable()
	{
		if (type() == MagicPointer)
		{
			return (unsigned int)value >> 14;
		}
		else
		{
			throw;
			return 0;
		}
	}
};

enum ObjectType
{
	_Binary = 0,
	_Array  = 1,
	_Frame  = 3
};

class Object
{
public:
	ULong header1;
	ULong header2;

	int objectSize()
	{
		return ((uint)header1) >> 8;
	}

	int flags()
	{
		return ((uint)header1) & 0xFF;
	}

	bool eightByte()
	{
		if ((uint)header2 == 1)
		{
			return false;
		}
		return true;
	}

	ObjectType type()
	{
		if ((unsigned int)header1 & okObjSlotted)
		{
			if ((unsigned int)header1 & okObjFrame)
			{
				return _Frame;
			}
			else
			{
				return _Array;
			}
		}
		else
		{
			return _Binary;
		}
	}
};

class Binary;
class Array;
class Frame;

class StrongCast
{
public:
	static class Object *ObjectC(Ref &ref)
	{
		StrongCast *ptr = ref.pointer();
		return (class Object *)ptr;
	}

	static class Array *Array(Ref &ref)
	{
		StrongCast *ptr = ref.pointer();
		if (ptr == 0)
			return 0;

		Object	 *o = (Object *)ptr;
		ObjectType t = o->type();
		if (t == _Array)
			return (class Array *)ptr;

		throw;
		return 0;
	}

	static class Frame *Frame(Ref &ref)
	{
		StrongCast *ptr = ref.pointer();
		if (ptr == 0)
			return 0;

		Object *o = (Object *)ptr;
		if (o->type() == _Frame)
			return (class Frame *)ptr;

		throw;
		return 0;
	}

	static class Binary *Binary(Ref &ref)
	{
		StrongCast *ptr = ref.pointer();
		if (ptr == 0)
			return 0;

		Object	 *o = (Object *)ptr;
		ObjectType t = o->type();
		if (t == _Binary)
			return (class Binary *)ptr;

		throw;
		return 0;
	}
};

class Binary : public Object
{
public:
	Ref  Class;
	char data[1];

	bool isNumber()
	{
		Binary *n = StrongCast::Binary(Class);

		if (strcmp(n->name(), "real") == 0)
		{
			return true;
		}
		return false;
	}

	bool isName()
	{
		RefType t = Class.type();

		if (t == Special)
		{
			if (Class.special() == kSymbolClass)
			{
				return true;
			}
		}
		return false;
	}

	char *name()
	{
		RefType t = Class.type();

		if (t == Special)
		{
			if (Class.special() == kSymbolClass)
			{
				return &data[4];
			}
		}
		throw;
		return 0;
	}

	void printRef(Ref ref)
	{
		Binary *n = StrongCast::Binary(Class);

		if (strcmpi(n->name(), "string") == 0)
		{
			// We'll just assume we are a string.
			PrintUnicodeString(data, (objectSize() - 12) / 2);
			return;
		}

		if (strcmpi(n->name(), "real") == 0)
		{
			// TODO: Byte swap?
			double *d = (double *)data;

			printf("%f (real)", *d);
			return;
		}

		printf("'%s' (@%06X)", n->name(), (uint)ref.value - 1);
	}
};

class Array : public Object
{
public:
	Ref Class;
	Ref slot[1];

	int numSlots()
	{
		return (objectSize() - 12) / 4;
	}

	void enumerateNames()
	{
		// This only works if we are a map.

		for (int i = 1; i < numSlots(); i++)
		{
			// Each slot should be a pointer to a symbol.  We don't
			// need to check, because an exception will be thrown
			// if this isn't right.

			Binary *s = StrongCast::Binary(slot[i]);

			printf(" %d: %s\n", i, s->name());
		}
	}

	int lookupSlot(char *name, int level = 0)
	{
		if (Class.type() != Integer)
		{
			printf("This is not a map!\n");
			// throw;
			return 0;
		}

		int j = 1;

		if ((int)slot[0].value != 2)
		{
			Array *a = StrongCast::Array(slot[0]);
			int	 n = a->lookupSlot(name, level + 1);

			if (n > 0)
			{
				return n;
			}
			j = -n;
		}

		int ns = numSlots();

		// First we check these slots for a match
		for (int i = 1; i < ns; i++)
		{
			// Each slot should be a pointer to a symbol.  We don't
			// need to check, because an exception will be thrown
			// if this isn't right.

			Binary *s = StrongCast::Binary(slot[i]);

			if (strcmp(name, s->name()) == 0)
				return j;
			j++;
		}

		// If we haven't found a match yet, return -j.

		if (level == 0)
			return 0;
		else
			return -j;
	}

	const char *literal(int i)
	{
		if (this == 0)
			return "None";

		if (slot[i].type() == Pointer)
		{
			Object *o = StrongCast::ObjectC(slot[i]);

			if (o->type() == _Binary)
			{
				Binary *s = StrongCast::Binary(slot[i]);
				if (s->isName())
				{
					return s->name();
				}
				else if (s->isNumber())
				{
					return "(Some Number)";
				}
				else
				{
					return "(?)";
				}
			}
			else
			{
				return "(?)";
			}
		}
		else if (slot[i].type() == Integer)
		{
			static char temp[256];
			sprintf(temp, "(int) %d", (uint)slot[i].value);
			return temp;
		}

		return "Undefined";
	}

	char *slotNumber(int num, int *jl = 0, int level = 0)
	{
		if (Class.type() != Integer)
		{
			printf("This is not a map!\n");
			// throw;
			return 0;
		}

		int j = 1;

		if ((int)slot[0].value != 2)
		{
			Array *a = StrongCast::Array(slot[0]);
			int	 jl;

			char *r = a->slotNumber(num, &jl, level + 1);

			if (r)
				return r;

			j = jl;
		}

		int ns = numSlots();

		// First we check these slots for a match
		for (int i = 1; i < ns; i++)
		{
			// Each slot should be a pointer to a symbol.  We don't
			// need to check, because an exception will be thrown
			// if this isn't right.

			Binary *s = StrongCast::Binary(slot[i]);

			if (num == j)
				return s->name();
			j++;
		}

		// If we haven't found a match yet, return -j.

		if (level == 0)
			return 0;
		else
		{
			*jl = j;
			return 0;
		}
	}
};

static bool IsBigEndian()
{
	const unsigned short test = 0x0001;
	return *((unsigned char *)&test) == 0;
}

static void DecodeInstruction(unsigned char *&c, int &a, int &b, bool print)
{
	a = (*c) >> 3;

	if (((*c) & 7) == 7)
	{
		// Three byte instruction
		if (print)
			printf("%02X ", (int)*c);
		c++;

		if (print)
			printf("%02X ", (int)*c);
		b = (int)*c << 8;
		c++;

		if (print)
			printf("%02X", (int)*c);
		b += (int)*c;
		c++;

		if (print)
			printf("  ");
	}
	else
	{
		// One byte instruction
		if (print)
			printf("%02X        ", (int)*c);
		b = (*c) & 7;
		c++;
	}
}

static void FindJumpTargets(int *jumpTargets, unsigned char *c,
									 unsigned char *end)
{
	int len = end - c;

	while (c < end)
	{
		int a, b;
		DecodeInstruction(c, a, b, false);

		if (a == 11 || a == 12 || a == 13 || a == 23)
		{
			jumpTargets[b] = 1;
		}
	}

	// Number the jump targets, starting with 1
	int jumpTargetCount = 1;
	for (int i = 0; i < len; i++)
	{
		if (jumpTargets[i])
		{
			jumpTargets[i] = jumpTargetCount++;
		}
	}
}

static void Disassemble(Binary *bin, Array *lit)
{
	unsigned char *c	 = (unsigned char *)bin->data;
	unsigned char *end = c + bin->objectSize() - 12;
	int *jumpTargets	 = (int *)malloc(sizeof(int) * (bin->objectSize() - 12));
	memset(jumpTargets, 0, sizeof(int) * (bin->objectSize() - 12));

	printf("  // Routine Length: %d bytes\n", bin->objectSize() - 12);
	printf("  __newtonscript_asm\n");
	printf("  {\n");

	FindJumpTargets(jumpTargets, c, end);

	bool branched = false;

	do
	{
		if (branched || jumpTargets[c - (unsigned char *)bin->data])
		{
			printf("\n");
		}
		if (jumpTargets[c - (unsigned char *)bin->data])
		{
			printf("  LINE_%d:\n", jumpTargets[c - (unsigned char *)bin->data]);
		}

		printf("  %4d: ", (int)(c - (unsigned char *)bin->data));

		int a, b;
		DecodeInstruction(c, a, b, true);
		branched = false;

		switch (a)
		{
		case 0:
			// Simple instructions
			switch (b)
			{
			case 00:
				printf("pop");
				break;
			case 01:
				printf("dup");
				break;
			case 02:
				printf("return");
				break;
			case 003:
				printf("push-self");
				break;
			case 004:
				printf("set-lex-scope");
				break;
			case 005:
				printf("iter-next");
				break;
			case 006:
				printf("iter-done");
				break;
			case 007:
				printf("pop-handlers");
				break;
			default:
				printf("(?) *** (?)");
			}
			break;

		case 3:
			printf("push '%s' (%d)", lit->literal(b), b);
			break;
		case 4:
			if (b & 0x8000)
			{
				b -= 0x8000;
				b = -b;
			}
			printf("push %d", b);
			break;
		case 5:
			printf("call <%d args>", b);
			break;
		case 6:
			printf("invoke <%d args>", b);
			break;
		case 7:
			printf("send <%d args>", b);
			break;
		case 8:
			printf("send-if-defined <%d args>", b);
			break;
		case 9:
			printf("resend <%d args>", b);
			break;
		case 10:
			printf("resend-if-defined <%d args>", b);
			break;
		case 11:
			printf("goto LINE_%d (%d)            // Branch", jumpTargets[b], b);
			branched = true;
			break;
		case 12:
			printf("if true goto LINE_%d (%d)    // Branch-if-true",
					 jumpTargets[b], b);
			branched = true;
			break;
		case 13:
			printf("if false goto LINE_%d (%d)   // Branch-if-false",
					 jumpTargets[b], b);
			branched = true;
			break;
		case 14:
			printf("find-var '%s' (%d)", lit->literal(b), b);
			break;
		case 15:
			printf("get-var LOCALS[%d]", b);
			break;
		case 16:
			printf("make-frame <%d slots>", b);
			break;
		case 17:
			if (b == 0xFFFF)
			{
				printf("load-integer      // make-array");
			}
			else
			{
				printf("make-array <%d slots>", b);
			}
			break;
		case 18:
			printf("get-path %d", b);
			break;
		case 19:
			printf("set-path %d", b);
			break;
		case 20:
			printf("set-var LOCALS[%d]", b);
			break;
		case 21:
			printf("find-and-set-var '%s' (%d)", lit->literal(b), b);
			break;
		case 22:
			printf("inc LOCALS[%d]", b);
			break;
		case 23:
			printf("if loopNotDone goto LINE_%d (%d)	// branch-if-loop-not-done",
					 jumpTargets[b], b);
			branched = true;
			break;
		case 24:
			// Primitive functions
			switch (b)
			{
			case 0:
				printf("add");
				break;
			case 1:
				printf("subtract");
				break;
			case 7:
				printf("multiply");
				break;
			case 8:
				printf("divide");
				break;
			case 9:
				printf("divide (int)");
				break;
			case 2:
				printf("aref");
				break;
			case 3:
				printf("set-aref");
				break;
			case 17:
				printf("new-iterator");
				break;
			case 18:
				printf("length");
				break;
			case 21:
				printf("add-array-slot");
				break;
			case 4:
				printf("equals?");
				break;
			case 6:
				printf("not-equals?");
				break;
			case 10:
				printf("less-than?");
				break;
			case 11:
				printf("greater-than?");
				break;
			case 13:
				printf("less-or-equal?");
				break;
			case 12:
				printf("greater-or-equal?");
				break;
			case 5:
				printf("not");
				break;
			case 14:
				printf("bit-and");
				break;
			case 15:
				printf("bit-or");
				break;
			case 16:
				printf("bit-not");
				break;
			case 20:
				printf("set-class");
				break;
			case 24:
				printf("class-of");
				break;
			case 19:
				printf("clone");
				break;
			case 22:
				printf("stringer");
				break;
			case 23:
				printf("has-path");
				break;

			default:
				printf("CALL unknown primitive function");
				break;
			}
			break;

		case 25:
			printf("new-handlers %d", b);
			break;

		default:
			printf("(?)");
			break;
		}
		printf("\n");

	} while (c < end);

	printf("  }\n");
	free(jumpTargets);
}

class Frame : public Object
{
public:
	Ref Map;
	Ref slot[1];

	int numSlots()
	{
		return (objectSize() - 12) / 4;
	}

	int lookupSlot(char *name)
	{
		// We need to look to our map, which is an array listing all
		// of the names.
		Array *a = StrongCast::Array(Map);
		return a->lookupSlot(name);
	}

	void printSlotContents(int i)
	{
		// It could be NIL, it could be a number, it could
		// be a symbol, etc.

		if ((uint)slot[i].value == 2)
		{
			printf("NIL");
			return;
		}

		if (slot[i].type() == Integer)
		{
			printf("%d", (int)slot[i]);
			return;
		}

		if (slot[i].type() == Pointer)
		{
			Object *o = StrongCast::ObjectC(slot[i]);

			if (o->type() == _Binary)
			{
				Binary *b = StrongCast::Binary(slot[i]);

				if (b->Class.type() == Special)
				{
					if (b->Class.special() == kSymbolClass)
					{
						printf("\"%s\"", b->name());
						return;
					}
				}
			}

			if (o->type() == _Binary)
			{
				// Maybe it's a code block.  :-)

				Binary *b = StrongCast::Binary(slot[i]);
				b->printRef(slot[i]);
				return;
			}

			if (o->type() == _Frame)
			{
				printf("Frame @%06X", (uint)slot[i].value - 1);
				return;
			}

			if (o->type() == _Array)
			{
				printf("Array @%06X", (uint)slot[i].value - 1);
				return;
			}

			printf("*** (Pointer to unknown type %d)", slot[i].type());
			return;
		}

		if (slot[i].type() == Special)
		{
			printf(" special %d", slot[i].special());
			return;
		}

		if (slot[i].type() == MagicPointer)
		{
			printf(" magic %d", slot[i].magicIndex());
			return;
		}

		if (slot[i].type() == Character)
		{
			printf(" character %d", slot[i].character());
			return;
		}

		printf("*** (Unknown type %d)", slot[i].type());
	}

	void enumerateSlots()
	{
		Array *a = StrongCast::Array(Map);

		// Bug fix March 25, 2001 -- this had been <, not <=
		for (int i = 1; i <= numSlots(); i++)
		{
			char *s = a->slotNumber(i);
			printf(" %s: ", s);

			if (strcmp(s, "instructions") == 0)
			{
				printf("\n");
				printf("  // These instructions occur at offset @%06X\n",
						 (uint)slot[i - 1].value - 1 + sizeof(Binary) - 1);

				Array *literals;

				if ((uint)slot[i].value == 2)
				{
					literals = 0;
					printf("  // No literals\n");
				}
				else
				{
					literals = StrongCast::Array(slot[i]);
					printf("  // Decoded literals\n");
				}

				Disassemble(StrongCast::Binary(slot[i - 1]), literals);
			}
			else
			{
				printSlotContents(i - 1);
			}
			printf("\n");
		}
	}
};

// ======================================================================
//  VARIABLES (public)
// ======================================================================

// ======================================================================
//  VARIABLES (external & static)
// ======================================================================

static char infile[1024];

static int			 _argc;
static char		  **_argv;
static const char *_optionS = "?h";
static int			 _optind;
static char			*_optarg;

static FILE *in;

static uint dataOffset;

// ======================================================================
//  FUNCTIONS (public)
// ======================================================================

int main(int argc, char *argv[])
{
	uint i;

	ParseArgs(argc, argv);

	printf("Input file: %s\n\n", infile);
	in = fopen(infile, "rb");
	if (in == 0)
	{
		printf("Error opening input file.\n");
		return 1;
	}

	int PackageLen = filelength(fileno(in));
	Package			= (char *)malloc(PackageLen);
	fread(Package, PackageLen, 1, in);
	fclose(in);

	// First read the package directory
	PackageDirectory *Dir;

	Dir = (PackageDirectory *)&Package[0];

	// Read in the package name and such
	int start =
		 sizeof(PackageDirectory) + sizeof(PartEntry) * (uint)Dir->numParts;

	printf("Package Name: ");
	PrintUnicodeString(&Package[start + Dir->name.offset()], Dir->name.length());
	printf("\n");

	printf("Copyright: ");
	PrintUnicodeString(&Package[start + Dir->copyright.offset()],
							 Dir->copyright.length());
	printf("\n");

	Dir->Dump();

	RelocationHeader *Reloc;

	dataOffset = Dir->directorySize;

	if (Dir->flags & kRelocationFlag)
	{
		Reloc = (RelocationHeader *)&Package[Dir->directorySize];
		dataOffset += Reloc->relocationSize;
	}

	int Offset = sizeof(PackageDirectory);

	// Then read each part in turn
	for (i = 0; i < Dir->numParts; i++)
	{
		PartEntry *Part;

		Part = (PartEntry *)&Package[Offset];
		Offset += sizeof(PartEntry);

		Part->Dump(i, start);

		// Read in the part data
		printf("OFFSET\t%d\n", dataOffset + Part->offset);

		if (Part->flags & pkNOSPart)
		{
			ReadNewtonScript(dataOffset + Part->offset,
								  dataOffset + Part->offset + Part->size);
		}
	}

	return 0;
}

// ======================================================================
//  FUNCTIONS (static)
// ======================================================================

static void HexDump(int start, int end, const char *title, int indent)
{

	char ind[8];
	for (int id = 0; id < indent; id++)
	{
		ind[id] = ' ';
	}
	ind[indent] = 0;

	printf("%sHex Dump [@%06X/%d] - %s\n%s{\n", ind, start, end - start, title,
			 ind);

	for (int i = start & 0xFFFFFFF0; i < end; i += 16)
	{
		printf("%s %06X  ", ind, i);
		int j;

		for (j = 0; j < 16; j++)
		{
			if (i + j >= start && i + j < end)
			{
				printf("%02X ", (unsigned char)Package[i + j]);
			}
			else
			{
				printf("   ");
			}
		}

		printf("| ");

		for (j = 0; j < 16; j++)
		{
			if (i + j >= start && i + j < end)
			{
				char c = Package[i + j];
				printf("%c", c >= 32 && c < 127 ? c : '.');
			}
			else
			{
				printf(" ");
			}
		}

		printf(" |\n");
	}
	printf("%s}\n", ind);
}

static void ReadNewtonScript(int start, int end)
{
	int offset = start;

	bool	  padeight = true;
	Object *Generic;
	Generic = (Object *)&Package[offset];

	// Determine the padding type
	padeight = Generic->eightByte();

	if (padeight)
	{
		printf("ALIGN\t8\n\n");
	}
	else
	{
		printf("ALIGN\t4\n\n");
	}

	// It should be an array
	if (Generic->type() != _Array)
	{
		printf("WARNING: First block is not an array.\n");
		//		return;
	}

	for (;;)
	{
		// Skip past the appropriate number of bytes
		int len = Generic->objectSize();

		if (padeight)
		{
			len += 7;
			len &= 0xFFFFFFF8;
		}
		else
		{
			len += 3;
			len &= 0xFFFFFFC;
		}

		offset += len;

		if (offset >= end)
			return;

		Generic = (Object *)&Package[offset];
		len	  = Generic->objectSize();

		Array	 *a;
		Binary *b;
		Frame	 *f;
		bool	  isSymbol;

		switch (Generic->type())
		{
		case _Array:
			a = (Array *)&Package[offset];

			printf("%s [@%06X/%d]\n", a->Class.type() == Integer ? "Map" : "Array",
					 offset, len);
			printf("{\n");

			if (a->Class.type() == Pointer)
			{
				// The pointer SHOULD be to a binary special.
				b = (Binary *)a->Class.pointer();

				if (b->Class.type() == Special)
				{
					if (b->Class.special() == kSymbolClass)
					{
						printf(" class: %s\n", &b->data[4]);
					}
				}
				else
				{
					printf(" Hmm.  Odd. %p %s.\n", a->Class.pointer(),
							 b->Class.typeName());
				}
			}
			else if (a->Class.type() == Integer)
			{
				// If there is a supermap, then a->slot[0] will be a
				// pointer, otherwise it will be NIL.

				int supermap = (int)a->slot[0].value;
				if (supermap == 2)
				{
					printf(" 0: --> NIL (parent)\n");
				}
				else
				{
					printf(" 0: --> %d (parent)\n", supermap - 1);
				}
				a->enumerateNames();

				// For a moment we will ignore the SuperMap
			}

			printf("}\n\n");
			break;

		case _Binary:
			b = (Binary *)&Package[offset];
			isSymbol =
				 b->Class.type() == Special && b->Class.special() == kSymbolClass;

			if (isSymbol)
			{
				printf("Symbol [@%06X/%d]\n", offset, len);
				printf("{\n");

				printf(" hash: %X\n", (uint)(*(ULong *)&b->data[0]));
				printf(" symbol: %s\n", &b->data[4]);
			}
			else
			{
				bool isString = false;
				bool isReal	  = false;
				bool skipDump = false;

				if (b->Class.type() == Pointer)
				{
					// The pointer SHOULD be to a binary special.
					Binary *bb = (Binary *)b->Class.pointer();

					if (bb->Class.type() == Special)
					{
						if (bb->Class.special() == kSymbolClass)
						{
							if (strcmp(&bb->data[4], "string") == 0)
							{
								printf("String [@%06X/%d]\n{\n", offset, len);
								isString = true;
								skipDump = true;
							}
							else if (strcmp(&bb->data[4], "Real") == 0)
							{
								printf("Real [@%06X/%d]\n{\n", offset, len);
								isReal	= true;
								skipDump = true;
							}
							else if (strcmp(&bb->data[4], "instructions") == 0)
							{
								printf("Instructions [@%06X/%d]\n{\n", offset, len);
								skipDump = true;
							}
							else
							{
								printf("Binary [@%06X/%d]\n{\n", offset, len);
							}

							printf(" class: %s\n", &bb->data[4]);
						}
						else
						{
							printf("Binary [@%06X/%d]\n{\n", offset, len);
						}
					}
					else
					{
						printf("Binary [@%06X/%d]\n{\n", offset, len);
						printf(" Hmm.  Odd. %p %s.\n", b->Class.pointer(),
								 bb->Class.typeName());
					}
				}
				else
				{
					printf("Binary [@%06X/%d]\n{\n", offset, len);
					printf(" classType: %s\n", b->Class.typeName());
				}

				if (isString)
				{
					printf(" value: ");
					int start = offset + sizeof(Binary) - 1;
					int len	 = b->objectSize() - sizeof(Binary) + 1;
					PrintUnicodeString(&Package[start], len / 2);
					printf("\n");
				}

				if (isReal)
				{
					// An 8-byte double
					double *d = (double *)&Package[offset + sizeof(Binary) - 1];
					printf(" value: %f\n", *d);
				}

				if (!skipDump)
				{
					HexDump(offset + sizeof(Binary) - 1, offset + b->objectSize(),
							  "Binary data", 1);
				}
			}

			printf("}\n\n");
			break;

		case _Frame:
			f = (Frame *)&Package[offset];
			printf("Frame [@%06X/%d]\n", offset, len);
			printf("{\n");

			// Find the class

			if (f->Map.type() == MagicPointer)
			{
				printf(" map: Magic\n");
			}

			// List the slots
			f->enumerateSlots();

			printf("}\n\n");

			break;
		}
	}
}

static void UnicodeToAscii(char *s, int len)
{
	// Convert 16-bit to 8-bit and replace non-ASCII characters with '.'.
	int offset = isBigEndian ? 0 : 1;
	for (int i = 0; i < len; i++)
	{
		char c	  = s[i * 2 + offset];
		char other = s[i * 2 + (1 - offset)];
		s[i] = (other == 0 && ((c == 0) || (c >= 32 && c <= 127))) ? c : '.';
	}
}

static void PrintUnicodeString(char *s, int len)
{
	char *tmp = (char *)malloc(len * 2 + 1);
	memcpy(tmp, s, len * 2 + 1);
	UnicodeToAscii(tmp, len);

	bool containsNewline = false;
	for (int i = 0; i < len; i++)
	{
		if (tmp[i] == '\r')
		{
			containsNewline = true;
			break;
		}
	}

	if (!containsNewline)
	{
		printf("\"%s\"", tmp);
	}
	else
	{
		printf("Multiline string:\n");
		printf("  >> ");
		for (int i = 0; i < len - 1; i++)
		{
			if (tmp[i] == '\r')
			{
				printf("\n  >> ");
			}
			else
			{
				printf("%c", tmp[i]);
			}
		}
	}
	free(tmp);
}

static void Banner()
{
	printf("PKGDUMP v1.00 Copyright (c) 1998 Robert J. Sundling, All Rights "
			 "Reserved.\n");
	printf("%s version compiled " __DATE__ "\n",
			 isBigEndian ? "Big Endian" : "Little Endian");
	printf("Absolute file offset format: @HEX_OFFSET/LENGTH_DECIMAL\n\n");
}

static void Help()
{
	printf("Invocation:\n\n");

	printf("  PKGDUMP filename[.pkg]\n\n");

	printf("filename[.pkg] specifies the package whose contents should be "
			 "dumped.\n");
	exit(0);
}

static void SuggestExtension(char *base, const char *ext)
{
	for (char *p = base + strlen(base); p >= base; p--)
	{
		if (*p == '\\' || *p == ':')
		{
			break;
		}

		if (*p == '.')
		{
			return;
		}
	}

	strcat(base, ext);
}

static void ParseArgs(int argc, char *argv[])
{
	_optind = 1;
	_argc	  = argc;
	_argv	  = argv;
	Banner();

	for (;;)
	{
		switch (GetOpt())
		{
		case 1024: // Invalid parameter
		case '?':  // Help
		case 'h':  // Help
			Help();
			return;

		case EOF: // End of parameters
			goto collect;
		}
	}

collect:
	// If there are any args left, the first is the input filename,

	if (_optind < _argc)
	{
		// If there is an input file specified, use it.
		strcpy(infile, _argv[_optind++]);
	}
	else
	{
		// Otherwise, give some help.
		Help();
	}

	SuggestExtension(infile, ".pkg");

	return;
}

static int GetOpt(void)
{
	static char *letP = NULL; // Remember next option char's location
	static char	 SW	= '-';  // Primary switch character
	static char	 SW2	= '/';  // Alternate switch character

	unsigned char ch;
	char			 *optP;

	if (_argc > _optind)
	{
		if (letP == NULL)
		{
			if ((letP = _argv[_optind]) == NULL ||
				 ((*(letP) != SW) && (*(letP) != SW2)))
			{
				letP++;
				goto gopEOF;
			}

			letP++;

			if (*letP == SW || *letP == SW2)
			{
				_optind++;
				goto gopEOF;
			}
		}

		if (0 == (ch = *(letP++)))
		{
			_optind++;
			goto gopEOF;
		}

		if (':' == ch || (optP = (char *)strchr(_optionS, ch)) == NULL)
		{
			goto gopError;
		}

		if (':' == *(++optP))
		{
			_optind++;
			if (0 == *letP)
			{
				if (_argc <= _optind)
					goto gopError;
				letP = _argv[_optind++];
			}
			_optarg = letP;
			letP	  = NULL;
		}
		else
		{
			if (0 == *letP)
			{
				_optind++;
				letP = NULL;
			}
			_optarg = NULL;
		}
		return ch;
	}

gopEOF:
	_optarg = letP = NULL;
	return EOF;

gopError:
	_optarg = NULL;
	return (1024);
}
