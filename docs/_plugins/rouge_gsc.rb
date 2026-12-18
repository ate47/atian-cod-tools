# frozen_string_literal: true

# Rouge lexer for the GSC/CSC language of Atian Tools, loaded by Jekyll from _plugins/.
# It is used by the ```gsc code blocks, the syntax comes from grammar/gsc.g4.
#
# This is a documentation highlighter, not a parser: it only needs to color the common tokens.

require 'rouge'

module Rouge
  module Lexers
    class Gsc < RegexLexer
      title 'GSC'
      desc 'GSC / CSC scripts of the Call of Duty engines (Atian Tools syntax)'
      tag 'gsc'
      aliases 'csc', 'gcsc'
      filenames '*.gsc', '*.csc', '*.gcsc'
      mimetypes 'text/x-gsc'

      def self.keywords
        @keywords ||= Set.new %w(
          if else for while do foreach in switch case default
          break continue goto return wait jumpdev
          function class var private autoexec event_handler detour constexpr new
          is not nop devop DevOp Devop Nop
        )
      end

      def self.call_modifiers
        @call_modifiers ||= Set.new %w(thread childthread threadendon builtin)
      end

      def self.constants
        @constants ||= Set.new %w(true false undefined)
      end

      def self.pseudo_variables
        @pseudo_variables ||= Set.new %w(self level game anim world classes)
      end

      # identifier, optionally with a script path (scripts\core_common\util)
      id = /[a-zA-Z_]\w*/
      path = /#{id}(?:[\\\/]\w+)*/

      state :whitespace do
        rule %r/\s+/m, Text
        rule %r(//.*$), Comment::Single
        rule %r(/\*), Comment::Multiline, :comment
      end

      state :comment do
        rule %r(\*/), Comment::Multiline, :pop!
        rule %r([^*]+), Comment::Multiline
        rule %r/\*/, Comment::Multiline
      end

      # the path of #using, #insert, #file, ... ends with a semicolon
      state :path do
        rule %r/\s+/, Text
        rule %r/[\w\\\/.]+/, Name::Namespace
        rule %r/;/, Punctuation, :pop!
        rule %r//, Text, :pop!
      end

      state :string do
        rule %r/"/, Str::Double, :pop!
        rule %r/\\./, Str::Escape
        rule %r/[^"\\]+/, Str::Double
      end

      state :root do
        mixin :whitespace

        # dev blocks
        rule %r(/#|#/), Comment::Special

        # hash strings (#"abc", #hash"abc", s"abc", r"abc", @"abc", ...) and localized strings (&"abc")
        rule %r/(?<![\w])(#[a-zA-Z0-9]*|[srt@%o]|&)(")/ do
          groups Str::Affix, Str::Double
          push :string
        end
        rule %r/"/, Str::Double, :string

        # preprocessor and script directives
        rule %r/#(?:using_animtree|using|include|insert|file|namespace)\b/, Comment::Preproc, :path
        rule %r/#(?:precache|constexpr|define|static_assert|ifdef|ifndef|if|elif|else|endif|undef)\b/, Comment::Preproc
        rule %r/#[a-zA-Z_]\w*/, Name::Constant # script hash

        # numbers
        rule %r/-?0[xX][0-9a-fA-F]+/, Num::Hex
        rule %r/-?0[bB][01]+/, Num::Bin
        rule %r/(?:\d*\.\d+|\d+\.\d*)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+/, Num::Float
        rule %r/\d+/, Num::Integer

        # animation trees, animations and function pointers
        rule %r/\$#{id}/, Name::Variable
        rule %r/%(?=[a-zA-Z_])/, Name::Variable, :anim
        rule %r/&(?=[a-zA-Z_@])/, Operator, :function_ref
        rule %r/(@)(#{id})(<)([\w\\\/.]+)(>)(::)(#{id})/ do
          groups Operator, Name::Namespace, Punctuation, Name::Namespace, Punctuation, Punctuation, Name::Function
        end

        # namespace::function
        rule %r/#{path}(?=\s*::)/, Name::Namespace
        rule %r/::/, Punctuation

        # detour target: detour name<path>::function
        rule %r/(<)([\w\\\/.]+)(>)(?=::)/ do
          groups Punctuation, Name::Namespace, Punctuation
        end

        # operators
        rule %r/<==|>==|===|!==|<<=|>>=|\.\.\./, Operator
        rule %r/\?\?|\?\.|=>|->|\+\+|--|&&|\|\||==|!=|<=|>=|<<|>>|[-+*\/%&|^~]=/, Operator
        rule %r/[-+*\/%&|^~!<>=?:@]/, Operator
        rule %r/[\[\](){};,.]/, Punctuation

        # words
        rule %r/#{id}/ do |m|
          word = m[0]
          tok = if self.class.keywords.include?(word)
            Keyword
          elsif self.class.call_modifiers.include?(word)
            Keyword::Pseudo
          elsif self.class.constants.include?(word)
            Keyword::Constant
          elsif self.class.pseudo_variables.include?(word)
            Name::Builtin::Pseudo
          elsif @current_stream.check(/\s*\(/)
            Name::Function
          else
            Name
          end
          token tok, word
        end
      end

      state :anim do
        rule %r/#{id}/, Name::Variable
        rule %r/::/, Punctuation
        rule %r//, Text, :pop!
      end

      state :function_ref do
        rule %r/#{id}(?=\s*::)/, Name::Namespace
        rule %r/::/, Punctuation
        rule %r/#{id}/, Name::Function, :pop!
        rule %r//, Text, :pop!
      end
    end
  end
end
