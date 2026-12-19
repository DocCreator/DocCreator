#ifndef NODE_H
#define NODE_H

#include <QObject>
#include <framework_global.h>

#include "element.h"
#include "docstyle.h"

#include <cassert>
#include <utility> //std::swap

namespace Doc
{
    template< class T >
    class Node : public Element
    {
    public:
        explicit Node(Document* document);
        ~Node();

        //B: the copies, implicit, shared the elements owned, and both deleted
        // them: a copy by value was a double free. Nodes are cloned, cf
        // clone(), not copied.
        Node(const Node &) = delete;
        Node &operator=(const Node &) = delete;

        virtual Node<T>* clone() = 0;

        virtual QList<T*> getElements() const { return _elements; }
        virtual Node<T>* getSelection() = 0;

        virtual void setOffset(int value);
        virtual int offset() const { return _index; }

        virtual void add(T* element) = 0;
        virtual void add(const QList<T*> &list) = 0;

        /*
          Append @a elements, which are new to this node and not null, at
          its end, and take ownership of them: what add() does for each of
          them, one after the other, with the cursor at the end -- as a
          document is loaded -- but in one pass.
          B: the loader added the elements one by one, and each add()
          walked all the elements already there (offset(), setOffset(),
          the test of a duplicate): loading a text block of n paragraphs
          took a time in n^2, 8.5 s for 20,000.
        */
        virtual void appendElements(const QList<T*> &elements);

        /*
          @return the elements of this node, which the caller now owns: the
          node is left with none, and a length of 0.
        */
        QList<T*> takeElements();

        virtual int removeBeforeCursor() = 0;
        virtual int removeAfterCursor() = 0;
        virtual int removeSelection();

        virtual bool isEmpty() const { return !_elements.count() && !length(); }
        virtual bool isAtBeginning() const { return !_index; }
        virtual bool isAtEnd() const { return _index >= length(); }

        virtual void select(int from, int to);

    protected:
        virtual T* currentElement() const;
        virtual T* previousElement() const;
        virtual T* nextElement() const;
        virtual void insertElement(int pos, T* element);
        virtual int getIndexFromOffset(int value);
        virtual void selectHandler(int from, int to) = 0;

    protected:
        QList<T*> _elements;
        int _index; // index to insert
        bool _isSplitting;
        bool _isSelecting;
        bool _isRemovingSelection;
        int _endOfSelection;

    };

    template< class T >
    Node<T>::Node(Document* document) : Element(document)
    {
        _index = 0;
        _isSplitting = false;
        _isSelecting = false;
        _isRemovingSelection = false;
        _endOfSelection = _index;
    }

    template< class T >
    Node<T>::~Node()
    {
      for (T* e : _elements) {
	delete e;
      }
      _elements.clear();

      _index = 0;
      _isSplitting = false;
      _isSelecting = false;
      _isRemovingSelection = false;
      _endOfSelection = _index;
    }

    template< class T >
    int Node<T>::removeSelection()
    {
        int offset = this->offset();
        if (this->isEmpty() || _endOfSelection == offset)
            return 0;

        _isRemovingSelection = true;
        int counter = 0;
        if (_endOfSelection < offset)
        {
            //B: compared _endOfSelection with offset, a copy that nothing
            // updated: the loop never ended. The offset is read again, and
            // the loop stops if nothing more can be removed.
            while (_endOfSelection < offset)
            {
                counter = counter + this->removeBeforeCursor();
                const int newOffset = this->offset();
                if (newOffset >= offset)
                    break;
                offset = newOffset;
            }
        }

        else
        {
            while (_endOfSelection != offset)
            {
                counter = counter + this->removeAfterCursor();
                _endOfSelection = _endOfSelection - 1;
            }
        }
        _isRemovingSelection = false;

        return counter;
    }

    template< class T >
    void Node<T>::select(int from, int to)
    {
        //B: with from > to, a node of leafs (DocString) looped forever in
        // removeSelection(), and a node of nodes (DocParagraph,
        // DocTextBlock), whose children are selected from the smallest
        // offset, removed nothing. The cursor goes to the smallest offset,
        // as GraphicsTextBlockItem did by ordering them before calling.
        if (from > to)
            std::swap(from, to);

        _isSelecting = true;
        selectHandler(from, to);
        _isSelecting = false;
    }

    template< class T >
    T* Node<T>::currentElement() const
    {
        if (isEmpty())
            return nullptr;

        T* next = nextElement();
        T* previous = previousElement();
        T* current = next;
        if (next == nullptr)
            current = previous;

        return current;
    }

    template< class T >
    void Node<T>::setOffset(int value)
    {
        int l = length();
        if (value < 0)
            value = 0;
        else if (value > l)
            value = l;

        _index = getIndexFromOffset(value);

        if (!_isSelecting && !_isRemovingSelection)
            _endOfSelection = this->offset();
    }

    template< class T >
    T* Node<T>::previousElement() const
    {
        if ((1 <= _index) && (_index <= _elements.count()))
            return _elements.at(_index - 1);

        return nullptr;
    }

    template< class T >
    T* Node<T>::nextElement() const
    {
        if ((0 <= _index) && (_index < _elements.count()))
            return _elements.at(_index);

        return nullptr;
    }

    /*
      The node takes ownership of @a element, so a refused insertion has
      to free it: every caller of add() drops the pointer right after.
      [B: the two refusals below returned without inserting and without
      freeing.] The duplicate is the exception: it is already in
      _elements, and the destructor will free it there.
    */
    template< class T >
    void Node<T>::insertElement(int pos, T* element)
    {
        if (pos < 0 || pos > _elements.count()) {
            delete element;
            return;
        }

	//B: exit() here used to throw away the document being edited.
	assert(! _elements.contains(element));
	if (_elements.contains(element)) {
	  return;
	}

        _index = pos;
        _elements.insert(pos, element);
        _index = pos+1;
        setLength(length() + element->length());
    }

    template< class T >
    void Node<T>::appendElements(const QList<T*> &elements)
    {
        //what insertElement() does at the end, for each of them
        int addedLength = 0;
        for (T* element : elements) {
            assert(element != nullptr);
            _elements.append(element);
            addedLength += element->length();
        }
        _index = _elements.count();
        setLength(length() + addedLength);
    }

    template< class T >
    QList<T*> Node<T>::takeElements()
    {
        QList<T*> elements;
        elements.swap(_elements);
        _index = 0;
        _endOfSelection = 0;
        //the length of the elements only: Element's, not an override, which
        // DocParagraph has, to keep its end of paragraph
        Element::setLength(0);
        return elements;
    }

    template< class T >
    int Node<T>::getIndexFromOffset(int value)
    {
        int counter = 0;

        while (value > 0)
        {
            if (counter < _elements.count())
            {
                T* e = _elements.at(counter);
                if (value < e->length())
                {
                    value = -1;
                    break;
                }
                value -= e->length();
            }
            else
            {
                value = -1;
                break;
            }
            ++counter;
        }
        return counter;
    }
}

#endif // NODE_H
