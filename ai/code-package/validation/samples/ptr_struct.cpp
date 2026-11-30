class Widget {
public:
	int value;
	Widget* next;
	int* data;
	int add(int* a, Widget* b);
};
int* global_ptr;
Widget* global_widget;
